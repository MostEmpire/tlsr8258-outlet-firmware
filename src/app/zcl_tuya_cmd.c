/*
 * zcl_tuya_cmd.c -- the command side of Tuya's manufacturer cluster 0xE000.
 *
 * zcl_tuya.c registers this as the cluster's command handler. Three commands
 * arrive here, each writing one of the three tables and then reporting the
 * matching attribute back so the coordinator sees what was stored:
 *
 *   0xF7  the weekly schedule    -> NV item 0xC1, attribute 0xD001
 *   0xF8  the alternating table  -> NV item 0xC2, attribute 0xD002
 *   0xFB  the countdown          -> NV item 0xC3, attribute 0xD003
 *
 * All three echo the raw payload into the shared scratch area at
 * zclTime_local_time, each into its own window, which is what the attribute
 * read then returns. The countdown's payload is base64 and is decoded first;
 * the other two are binary records.
 *
 * BUG, reproduced deliberately: the 0xF7 parse loop never advances its
 * destination. It clears all ten schedule slots, then writes every record it
 * parses into slot 0, so only the last one survives. The 0xF8 loop immediately
 * below it does advance, entry by entry, and stops after six -- which is what
 * the missing increment in 0xF7 should have looked like. The effect is that the
 * outlet accepts a multi-entry weekly schedule and keeps one entry of it.
 *
 * Parked, and badly: 657 of the 704 bytes *differ*. Only 47 match, which is
 * what a structural similarity of 0.201 looks like -- the same work emitted in a
 * very different order. Earlier notes said "657 of 704" without saying which
 * way round, and round 115 read it as 657 matching and drew the wrong
 * conclusion from it for a while. The instruction counts do agree, 339 against
 * 339, and the opening runs instruction for instruction up to the direction
 * test; past that the two diverge almost everywhere.
 *
 * The first is where the epilogue sits. Every path in the firmware jumps to one
 * shared exit placed immediately after the direction test, so the failure
 * return falls straight into it and the body is jumped over; this build puts
 * the same shared exit at the end. Restructuring the three commands to converge
 * on a single `return status' was what got the instruction counts to agree, but
 * it did not move the block. Tried after that: returning the constant rather
 * than the variable, and inverting the guard. Neither changed a byte.
 *
 * The second is the frame: 64 bytes against this build's 56. The firmware
 * spills ten slots through the ten-byte parse loop where this build keeps more
 * of it in registers, which is the same register-allocation ceiling the other
 * parked functions sit against.
 *
 * The size agreeing at 704 was a coincidence and not a signal: it came from
 * sixteen redundant byte stores that happened to cost what the missing content
 * costs. See the note above the function.
 */

/*
 * Copyright (C) 2026 The tlsr8258-outlet-firmware authors.
 *
 * This file is free software: you can redistribute it and/or modify it under
 * the terms of the GNU Lesser General Public License as published by the Free
 * Software Foundation, either version 3 of the License, or (at your option)
 * any later version.
 *
 * It is distributed in the hope that it will be useful, but WITHOUT ANY
 * WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE. See the GNU Lesser General Public License for
 * more details. You should have received a copy of the GNU Lesser General
 * Public License and the GNU General Public License along with it (COPYING.LESSER
 * and COPYING); if not, see <https://www.gnu.org/licenses/>.
 *
 * SPDX-License-Identifier: LGPL-3.0-or-later
 */
#include "fw.h"
#include "sdk_string.h"
#include "app_onoff.h"
#include "app_persistence.h"
#include "app_attributes.h"
#include "app_runtime.h"
#include "app_timers.h"
#include "app_zcl_tables.h"
#include "app_base64.h"

#include "sw_timer.h"
#include "app_schedule.h"
#include "zcl_reporting.h"
#include "sdk_drv_nv.h"
#include "sdk_zcl_const.h"

/* Tuya's commands on cluster 0xE000. */
#define TUYA_CMD_SET_SCHEDULE      0xf7
#define TUYA_CMD_SET_ALTERNATING   0xf8
#define TUYA_CMD_SET_COUNTDOWN     0xfb

/* The attributes reported back, one per table. */
#define TUYA_ATTR_SCHEDULE         0xd001
#define TUYA_ATTR_ALTERNATING      0xd002
#define TUYA_ATTR_COUNTDOWN        0xd003

/*
 * How much of a payload is echoed back at most. The cap is not the payload
 * size: a 64-byte schedule or alternating echo runs one byte past its 63-byte
 * payload, and a countdown echo of more than 15 bytes runs on into the
 * schedule window. That is the firmware's own overrun and is kept as it is;
 * app_attributes.h records which field each echo overwrites.
 */
#define ECHO_MAX              64

/* The 0xFB payload is short; anything longer than this echoes the full 64. */
#define COUNTDOWN_SHORT_LEN   16

/* Six ten-byte records after the two-byte header. */
#define ALTERNATING_PAYLOAD_END  (2 + ALTERNATING_ENTRIES * 10)

/* Set in the frame control byte when the command travels server-to-client. */
#define ZCL_FRAME_CTRL_DIRECTION   0x08


/*
 * The biggest parked application function: 676 bytes against the firmware's 708,
 * with block layout and about 32 bytes of content still to find.
 *
 * The echo windows are written by field name. That cost four bytes and moved
 * the countdown echo off the firmware's addressing: the firmware stores the
 * length through the storage base and adds 5 to the same register for the
 * copy, where this build loads &countdown.payload as a pool word of its own.
 * Writing through a byte pointer at raw offsets 4/5 reproduced the add, but
 * the address is the same either way and the names are what the fields are.
 *
 * The dispatch order is not the difference -- the firmware tests 0xF8, 0xFB,
 * 0xF7, which is the order below. What differs is where the bodies land: the
 * firmware falls through into the *last* arm tested and puts the first two out
 * of line, so its layout is the reverse of its test order. Hinting the first arm
 * unlikely with __builtin_expect takes structural similarity from 0.201 to
 * 0.359, which settles that block placement is part of the gap, but no hint
 * makes the size land -- the variants come out 696, 700, 704, 712, 716 -- so
 * none is committed. A hint that does not produce an exact match is not evidence
 * about the vendor's source.
 *
 * Round 115 found that the size had been lying. The two functions call exactly
 * the same thirteen things -- three memcpy, three zcl_reportAttrChanged, two
 * swTimerStop, and one each of app_scheduleCfgSaveToNv, app_calendarCfgSaveToNv,
 * app_base64Decode, nv_flashWriteNew and app_onOffTimerRefresh -- so nothing is
 * missing at the call level. But the instruction histograms disagreed by
 * exactly sixteen byte stores, which is the sixteen-byte `decoded' buffer being
 * zeroed one byte at a time here and with four word stores in the firmware.
 * Writing it as an initialiser brings tstorerb to 27, the firmware's own count,
 * and drops the function to 680: the old form was inflating this build by 24
 * bytes and hiding a 28-byte shortfall behind a 4-byte one.
 *
 * Round 116 corrected that measurement in turn. The histogram had been counting
 * the literal pool as code: the firmware's last seven `tshftls' are pool words
 * at 0x1282c and beyond, not instructions. Comparing code only -- 0x12590 to
 * 0x1282c against this build's text minus its .word entries -- the picture is
 * different and much less dramatic:
 *
 *   firmware 321 instructions, ours 307. The gap is fourteen, and it is
 *   tmov -9, tmovs -6, tadd -3, tstorer -3 against tadds +11.
 *
 * That is the register-allocation signature, not missing logic: the firmware
 * keeps more in r8-r11 and moves them in and out, which is also why its frame is
 * 64 bytes to this build's 56. tshftls is short by two, not nine, so the
 * big-endian field work is essentially the same on both sides.
 *
 * The one apparent content lead did not survive either. The firmware's pool
 * holds an address this build has no literal for, and a nearest-symbol lookup
 * called it appCalendarCfg+66; it is &appScheduleCfg.countdownSeconds, which
 * this source already passes to nv_flashWriteNew. GCC simply materialises it as
 * its own pool word where this build computes base+136.
 *
 * So this function looks like the other parked ones after all: block layout plus
 * register allocation, with no missing work identified.
 *
 * Also tried and rejected: memset (680 but a different shape), four u32 stores
 * through a cast (680), and aligned(4) alone (no change at all).
 *
 * Round 589 (now 648 differing at 676 against 708). Two reads of the image:
 * dataLen is loaded once, as the u16 it is, before the command test, and
 * narrowed to a byte in each arm; and the test order 0xF8, 0xFB, 0xF7 is
 * also exactly the decision tree GCC builds for a switch over {F7, F8, FB}
 * (root F8, then its two leaves). As a switch, in each of the six case
 * orders: 648 (676 bytes); with len read once at the top as well, 638
 * (664); the if chain with len at the top, 659 (696). The image's
 * alternating loop also builds each u16 and masks it with 255 before the
 * low-byte store, and indexes the table by j*11 alongside a second running
 * offset -- not reproduced yet.
 * Remaining difference is compiler-only (round 590): the image's high dataLen byte is read but narrowed away, the 6-entry exit as p == pData + 62 vs a counter (same source test), table bases as adds vs pool words.
 */
u8 zcl_tuya_cmdHandler(void *message)
{
	zclIncoming_t *pInMsg = message;
	u8 *pData;
	u8 *p;
	u8 *end;
	u8  len;
	u8  echoLen;
	u8  status = ZCL_STA_UNSUP_CLUSTER_COMMAND;
	int i;
	int j;

	/*
	 * The status is set to the failure before anything is tested and each
	 * command overwrites it, which is what gives the firmware one shared
	 * epilogue reached from every path rather than a return per case.
	 */
	if(pInMsg->hdr.frmCtrl & ZCL_FRAME_CTRL_DIRECTION){
		return ZCL_STA_UNSUP_CLUSTER_COMMAND;
	}

	pData = pInMsg->pData;

	if(pInMsg->hdr.cmd == TUYA_CMD_SET_ALTERNATING){
		len = pInMsg->dataLen;
		p   = pData + 2;

		for(j = 0; j < ALTERNATING_ENTRIES; j++){
			appScheduleCfg.alternating[j].used = 0;
		}
		swTimerStop(&appAlternatingSwTimer);

		echoLen = len;
		end     = pData + len;
		j       = 0;

		while(end > p){
			u8 enabled     = p[0];
			u8 weekdayMask = p[1];
			u16 start      = (p[2] << 8) | p[3];
			u16 stop       = (p[4] << 8) | p[5];
			u16 onMin      = (p[6] << 8) | p[7];
			u16 offMin     = (p[8] << 8) | p[9];

			if(p == pData + ALTERNATING_PAYLOAD_END){
				break;
			}
			p += 10;

			appScheduleCfg.alternating[j].used            = 1;
			appScheduleCfg.alternating[j].enabled         = enabled;
			appScheduleCfg.alternating[j].startMinuteOfDay = start;
			appScheduleCfg.alternating[j].endMinuteOfDay   = stop;
			appScheduleCfg.alternating[j].weekdayMask      = weekdayMask;
			appScheduleCfg.alternating[j].onDurationMin    = onMin;
			appScheduleCfg.alternating[j].offDurationMin   = offMin;
			j++;
		}

		appScheduleCfg.windowLatched = 0;

		appTimeTuyaStorage.alternating.length = len;
		if(len > ECHO_MAX){
			echoLen = ECHO_MAX;
		}
		memcpy(appTimeTuyaStorage.alternating.payload, pData, echoLen);

		app_calendarCfgSaveToNv();
		zcl_reportAttrChanged(appSrcEndpoint, ZCL_CLUSTER_TUYA_PRIVATE,
		                      TUYA_ATTR_ALTERNATING);
		status = ZCL_STA_SUCCESS;

	}else if(pInMsg->hdr.cmd == TUYA_CMD_SET_COUNTDOWN){
		u8 decoded[16] = {0};

		len = pInMsg->dataLen;


		swTimerStop(&appCountdownTimer);
		echoLen = len;
		app_base64Decode(decoded, pData, len);

		appScheduleCfg.countdownSeconds = 0;
		if(decoded[0] != 0){
			appScheduleCfg.countdownSeconds =
			        (decoded[1] << 8) | decoded[2];
		}

		nv_flashWriteNew(1, NV_MODULE_ZCL, NV_ITEM_SECONDS, 2,
		                 (u8 *)&appScheduleCfg.countdownSeconds);

		if(len == 0){
			appTimeTuyaStorage.countdown.length = 1;
		}else{
			appTimeTuyaStorage.countdown.length = len;
			if(len > COUNTDOWN_SHORT_LEN){
				echoLen = ECHO_MAX;
			}
		}
		memcpy(appTimeTuyaStorage.countdown.payload, pData, echoLen);

		zcl_reportAttrChanged(appSrcEndpoint, ZCL_CLUSTER_TUYA_PRIVATE,
		                      TUYA_ATTR_COUNTDOWN);
		app_onOffTimerRefresh();
		status = ZCL_STA_SUCCESS;

	}else if(pInMsg->hdr.cmd == TUYA_CMD_SET_SCHEDULE){
		len	 = pInMsg->dataLen;
		p   = pData + 2;

		for(i = 0; i < SCHEDULE_ENTRIES; i++){
			appScheduleCfg.schedule[i].used = 0;
		}

		echoLen = len;
		end     = pData + len;

		while(end > p){
			/* Slot 0 every time -- see the note at the top of the file. */
			appScheduleCfg.schedule[0].used             = 1;
			appScheduleCfg.schedule[0].enabled          = p[0];
			appScheduleCfg.schedule[0].startMinuteOfDay = (p[2] << 8) | p[3];
			appScheduleCfg.schedule[0].endMinuteOfDay   = (p[4] << 8) | p[5];
			appScheduleCfg.schedule[0].weekdayMask      = p[1];
			p += 6;
		}

		appScheduleCfg.windowLatched = 0;

		appTimeTuyaStorage.schedule.length = len;
		if(len > ECHO_MAX){
			echoLen = ECHO_MAX;
		}
		memcpy(appTimeTuyaStorage.schedule.payload, pData, echoLen);

		app_scheduleCfgSaveToNv();
		zcl_reportAttrChanged(appSrcEndpoint, ZCL_CLUSTER_TUYA_PRIVATE,
		                      TUYA_ATTR_SCHEDULE);
		status = ZCL_STA_SUCCESS;
	}

	return status;
}
