/*
 * zcl_reporting.c -- the half of the SDK's zcl_reporting.c that this build
 * rewrote: the value-change test and the reporting timer.
 *
 * It is here rather than compiled from the SDK because the SDK's file no longer
 * describes it. The SDK gives each table entry two per-second counters,
 * minIntCnt and maxIntCnt, and ticks them once a second. This build has neither
 * field. In their place is a single u32 at entry +0, counting down in
 * *milliseconds*, and the tick subtracts however long has actually elapsed.
 * Half the SDK's file refers to fields that do not exist, so it will not even
 * compile against the real struct.
 *
 * What is here: reportableChangeValueChk and reportAttr, both byte-exact, and
 * the tick itself, reportAttrTimerCb at 0x7d28, functionally reconstructed
 * at the end of this file (not byte-exact; see its notes).
 *
 * reportableChangeValueChk below is the SDK's text with one change, and it is
 * the SDK's text deliberately -- the firmware's copy is byte-identical to it
 * once the change is applied, so keeping it recognisable is worth more than
 * rewriting it. The change: the switch covers far more data types. The SDK
 * spans UINT8..INT32, so GCC builds a jump table over 0x20..0x2b and the range
 * check reads `(dataType - 32) <= 11'. The firmware's reads `(dataType - 8) <=
 * 41' -- a table over 0x08..0x31 -- and the 42 entries of that table, at
 * 0x2c79c, say exactly which of the *same* bodies each added type reuses:
 * data, boolean, bitmap and enum are folded onto the unsigned case of matching
 * width. No body changes, which is why 480 bytes of code came out identical
 * with only the two range-check immediates differing.
 */

/*
 * Copyright (c) 2021, Telink Semiconductor (Shanghai) Co., Ltd. ("TELINK")
 *   (the Telink Zigbee SDK, whose functions this file replaces)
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
 * The parts taken from the Telink Zigbee SDK are also available under the
 * Apache License, Version 2.0 (external/SDK/LICENSE.txt).
 *
 * SPDX-License-Identifier: LGPL-3.0-or-later
 */
#include "zcl_reporting_tab.h"
#include "sdk_string.h"
#include "sdk_drv_hw.h"
#include "sdk_zcl.h"
#include "sdk_zcl_const.h"
#include "sdk_aps.h"
#include "app_timers.h"
#include "zb_api_fns.h"

#define NULL    ((void *)0)
/* TRUE is fw.h's (!FALSE), proj/common/types.h's spelling, which is what
 * reportableChangeValueChk needs; see there. */
typedef s32 s24;          /* proj/common/types.h */
typedef u32 u24;

/* proj/common/utility.h */
#define BUILD_U16(lo, hi)         ( (unsigned short)((((hi) & 0x00FF) << 8) + ((lo) & 0x00FF)) )
#define BUILD_U24(b0, b1, b2)     ( (unsigned int)((((b2) & 0x000000FF) << 16) + (((b1) & 0x000000FF) << 8) + ((b0) & 0x000000FF)) )
#define BUILD_U32(b0, b1, b2, b3) ( (unsigned int)((((b3) & 0x000000FF) << 24) + (((b2) & 0x000000FF) << 16) + (((b1) & 0x000000FF) << 8) + ((b0) & 0x000000FF)) )
#define BUILD_S16(lo, hi)         ( (signed short)((((hi) & 0x00FF) << 8) + ((lo) & 0x00FF)) )
#define BUILD_S24(b0, b1, b2)     ( (signed int)((((b2) & 0x000000FF) << 16) + (((b1) & 0x000000FF) << 8) + ((b0) & 0x000000FF)) )
#define BUILD_S32(b0, b1, b2, b3) ( (signed int)((((b3) & 0x000000FF) << 24) + (((b2) & 0x000000FF) << 16) + (((b1) & 0x000000FF) << 8) + ((b0) & 0x000000FF)) )

/* zigbee/af/zb_af.h; reportAttr's stores are the offset evidence recorded
 * in af_types.h. */
#include "af_types.h"           /* epInfo_t */
#include "zcl_reporting.h"

#define ZCL_FRAME_SERVER_CLIENT_DIR  1

#define TL_SETSTRUCTCONTENT(s, v)  (memset((u8 *)&s, v, sizeof(s)))
#define ZCL_SEQ_NUM                (zcl_seqNum++)
#define zcl_sendReportCmd(a,b,c,d,e,f,g,h) 	(zcl_report((a), (b), (c), (d), ZCL_SEQ_NUM, MANUFACTURER_CODE_NONE, (e), (f), (g), (h)))


/*
 * TRUE if the attribute has moved by more than its reportable change:
 * |cur - prev| > change, compared in the attribute's own type. All three values
 * are little-endian byte arrays of the data type's width. Types without a case
 * here (floats, strings) never report a change, and the types wider than four
 * bytes (BITMAP40..64, UINT48) are compared on their low four bytes only.
 */
bool reportableChangeValueChk(u8 dataType, u8 *curValue, u8 *prevValue, u8 *reportableChange)
{
	bool needReport = FALSE;

	switch(dataType)
	{
		case ZCL_DATA_TYPE_DATA8: case ZCL_DATA_TYPE_BOOLEAN: case ZCL_DATA_TYPE_BITMAP8: case ZCL_DATA_TYPE_ENUM8:
		case ZCL_DATA_TYPE_UINT8:
			{
				u8 P = prevValue[0];
				u8 C = curValue[0];
				u8 R = reportableChange[0];
				if(P >= C){
					needReport = ((P - C) > R) ? TRUE : FALSE;
				}else{
					needReport = ((C - P) > R) ? TRUE : FALSE;
				}
			}
			break;
		case ZCL_DATA_TYPE_BITMAP16: case ZCL_DATA_TYPE_ENUM16:
		case ZCL_DATA_TYPE_UINT16:
			{
				u16 P = BUILD_U16(prevValue[0], prevValue[1]);
				u16 C = BUILD_U16(curValue[0], curValue[1]);
				u16 R = BUILD_U16(reportableChange[0], reportableChange[1]);

				if(P >= C){
					needReport = ((P - C) > R) ? TRUE : FALSE;
				}else{
					needReport = ((C - P) > R) ? TRUE : FALSE;
				}
			}
			break;
		case ZCL_DATA_TYPE_BITMAP24:
		case ZCL_DATA_TYPE_UINT24:
			{
				u24 P = BUILD_U24(prevValue[0], prevValue[1], prevValue[2]); // *((u24 *)prevValue);
				u24 C = BUILD_U24(curValue[0], curValue[1], curValue[2]); // *((u24 *)curValue);
				u24 R = BUILD_U24(reportableChange[0], reportableChange[1], reportableChange[2]); // *((u24 *)reportableChange);
				if(P >= C){
					needReport = ((P - C) > R) ? TRUE : FALSE;
				}else{
					needReport = ((C - P) > R) ? TRUE : FALSE;
				}
			}
			break;
		case ZCL_DATA_TYPE_BITMAP32: case ZCL_DATA_TYPE_BITMAP40: case ZCL_DATA_TYPE_BITMAP48:
		case ZCL_DATA_TYPE_BITMAP56: case ZCL_DATA_TYPE_BITMAP64: case ZCL_DATA_TYPE_UINT48:
		case ZCL_DATA_TYPE_UINT32:
			{
				u32 P = BUILD_U32(prevValue[0], prevValue[1], prevValue[2], prevValue[3]); // *((u32 *)prevValue);
				u32 C = BUILD_U32(curValue[0], curValue[1], curValue[2], curValue[3]); // *((u32 *)curValue);
				u32 R = BUILD_U32(reportableChange[0], reportableChange[1], reportableChange[2], reportableChange[3]); // *((u32 *)reportableChange);
				if(P >= C){
					needReport = ((P - C) > R) ? TRUE : FALSE;
				}else{
					needReport = ((C - P) > R) ? TRUE : FALSE;
				}
			}
			break;
		case ZCL_DATA_TYPE_INT8:
			{
				s8 P = (s8)prevValue[0];
				s8 C = (s8)curValue[0];
				s8 R = (s8)reportableChange[0];
				if(P >= C){
					needReport = ((P - C) > R) ? TRUE : FALSE;
				}else{
					needReport = ((C - P) > R) ? TRUE : FALSE;
				}
			}
			break;
		case ZCL_DATA_TYPE_INT16:
			{
				s16 P = BUILD_S16(prevValue[0], prevValue[1]);
				s16 C = BUILD_S16(curValue[0], curValue[1]);
				s16 R = BUILD_S16(reportableChange[0], reportableChange[1]);

				if(P >= C){
					needReport = ((P - C) > R) ? TRUE : FALSE;
				}else{
					needReport = ((C - P) > R) ? TRUE : FALSE;
				}
			}
			break;
		case ZCL_DATA_TYPE_INT24:
			{
				s24 P = BUILD_S24(prevValue[0], prevValue[1], prevValue[2]); // *((s24 *)prevValue);
				s24 C = BUILD_S24(curValue[0], curValue[1], curValue[2]); // *((s24 *)curValue);
				s24 R = BUILD_S24(reportableChange[0], reportableChange[1], reportableChange[2]); // *((s24 *)reportableChange);
				if(P >= C){
					needReport = ((P - C) > R) ? TRUE : FALSE;
				}else{
					needReport = ((C - P) > R) ? TRUE : FALSE;
				}
			}
			break;
		case ZCL_DATA_TYPE_INT32:
			{
				s32 P = BUILD_S32(prevValue[0], prevValue[1], prevValue[2], prevValue[3]); // *((s32 *)prevValue);
				s32 C = BUILD_S32(curValue[0], curValue[1], curValue[2], curValue[3]); // *((s32 *)curValue);
				s32 R = BUILD_S32(reportableChange[0], reportableChange[1], reportableChange[2], reportableChange[3]); // *((s32 *)reportableChange);
				if(P >= C){
					needReport = ((P - C) > R) ? TRUE : FALSE;
				}else{
					needReport = ((C - P) > R) ? TRUE : FALSE;
				}
			}
			break;
			/*
		case ZCL_DATA_TYPE_SINGLE_PREC:
			{
				float P = *((float *)prevValue);
				float C = *((float *)curValue);
				float R = *((float *)reportableChange);
				if(P >= C){
					needReport = ((P - C) > R) ? TRUE : FALSE;
				}else{
					needReport = ((C - P) > R) ? TRUE : FALSE;
				}
			}
			break;
		case ZCL_DATA_TYPE_DOUBLE_PREC:
			{
				double P = *((double *)prevValue);
				double C = *((double *)curValue);
				double R = *((double *)reportableChange);
				if(P >= C){
					needReport = ((P - C) > R) ? TRUE : FALSE;
				}else{
					needReport = ((C - P) > R) ? TRUE : FALSE;
				}
			}
			break;
			*/
		default:
			break;
	}

	return needReport;
}

/*********************************************************************
 * @fn      reportAttr
 *
 * @brief
 *
 * @param   pEntry
 *
 * @return	NULL
 */


/*
 * reportAttr -- send one attribute report.
 *
 * Three changes from the SDK, all visible at 0x7c64:
 *
 *  - dstEpInfo is zeroed *before* the binding lookup, not after.
 *  - the lookup no longer decides whether to report, only where to. The SDK
 *    returns when the attribute is bound nowhere; this build falls back to a
 *    fixed destination -- endpoint 1 at reportDstShortAddr, which is the
 *    coordinator -- so a plug reports whether or not anyone has bound it.
 *  - the zcl_getAttrSize and memcpy into pEntry->prevData are gone. prevData
 *    is therefore not refreshed here; whatever compares against it must do its
 *    own copy.
 */
void reportAttr(reportCfgInfo_t *pEntry)
{
	epInfo_t dstEpInfo;
	TL_SETSTRUCTCONTENT(dstEpInfo, 0);

	if(!zb_bindingTblSearched(pEntry->clusterID, pEntry->endPoint)){
		dstEpInfo.dstAddrMode = APS_SHORT_DSTADDR_WITHEP;
		dstEpInfo.dstEp = 1;
		dstEpInfo.dstAddr.shortAddr = reportDstShortAddr;
	}else{
		dstEpInfo.dstAddrMode = APS_DSTADDR_EP_NOTPRESETNT;
	}

	dstEpInfo.profileId = pEntry->profileID;

	zclAttrInfo_t *pAttrEntry = zcl_findAttribute(pEntry->endPoint, pEntry->clusterID, pEntry->attrID);
	if(!pAttrEntry){
		//should not happen.
		ZB_EXCEPTION_POST_AT(434, SYS_EXCEPTTION_ZB_ZCL_ENTRY);
		return;
	}

	zcl_sendReportCmd(pEntry->endPoint, &dstEpInfo,  TRUE, ZCL_FRAME_SERVER_CLIENT_DIR,
					  pEntry->clusterID, pAttrEntry->id, pAttrEntry->type, pAttrEntry->data);
}


/*
 * reportAttrTimerCb -- the tick, 0x7d28. Its timer is swTimerTab's entry at
 * 0x842744 and its address sits in .data at SRAM 0x84202c.
 *
 * NOT YET BYTE-EXACT, and deliberately not registered as a unit: the build
 * still takes these 408 bytes from carved assembly, so the byte gate is
 * untouched. What is below compiles to 416 bytes that match the firmware
 * instruction for instruction -- same three loops, same arithmetic, same
 * branch targets -- and differ only in register allocation. GCC pins two base
 * pointers (&reportingTab and &reportCfgInfo[0].used) across all three loops
 * and spills two values to an 8-byte frame; ours keeps a 4-byte frame and
 * rematerialises them, which costs the 8 bytes. Reordering the source, hoisting
 * the declarations and flipping the branch polarity all leave it unchanged, so
 * it is an allocator outcome rather than something the source is saying wrong.
 *
 * It is kept here because it is right about what the firmware does, and being
 * readable is the point; the address stays carved until the shape is found.
 *
 * Nothing about it resembles the SDK's function of the same name, which ticks
 * once a second and decrements two per-entry counters that this build does not
 * have. Three passes:
 *
 *   1. take the elapsed time off every entry's countdown, clamped at zero;
 *   2. for every entry that reached zero, reload maxInterval seconds -- or an
 *      hour if maxInterval is zero -- and then, if the entry still has reports
 *      owed, spend one: report it, remember the sequence number, and come back
 *      in 100..227 ms rather than waiting the whole interval again. An entry
 *      with none owed is given one, so it reports once per maxInterval;
 *   3. return the shortest countdown in the table, which swTimerRun makes the
 *      next period. All-zero means nothing is due, and 0xffffffff -- no used
 *      entries at all -- reads as -1 and stops the timer.
 */
/* static, and kept anyway: internal linkage is what lets this coexist with the
 * absolute definition build.py emits for the carved 0x7d28, and `used' stops
 * GCC dropping a function nothing in this file calls. Both go away the day it
 * becomes byte-exact and gets registered as a unit. */
/*
 * Round 141 measured this one against the current tooling and it is closer than
 * it looks: **194 instructions on each side and the same 408-byte extent**, with
 * the mnemonics identical for the first 59 of them. Nothing is missing.
 *
 * What differs is register allocation, and its root is visible in the prologue:
 * the firmware reserves eight bytes of stack where this build reserves four. It
 * spills the entry pointer *and* one more value across the loop; this build
 * keeps that second value in a register and pays for it with different
 * assignments from offset 0x34 onwards, then a reordering of four moves at 0x78.
 *
 * So the bytes differ from early on while the mnemonics agree, which is the
 * signature of allocation rather than of structure. Registering it was tried and
 * rejected: the size matches exactly and 58 byte ranges differ.
 *
 * Round 142 found what the extra stack slot holds, and it is not a spill of
 * anything this source names. At +0xa4 the firmware does
 *
 *     ldr r7, [r4, r0]      the *aligned* word at reportingTab + 40*i
 *     str r7, [sp, #4]
 *     asr r7, r7, #8
 *
 * Entries start at offset 1, so an entry's own fields are never 4-aligned; the
 * firmware reads the aligned word one byte below and shifts, getting the low
 * three bytes of reportCntMs in two instructions. It is the same trick this
 * header already documents for attrID at +8, and it needs only that the table's
 * alignment be known -- which it is, and is declared.
 *
 * This build does not use it here, and the source cannot ask for it. Writing the
 * loop with `reportingTab.reportCfgInfo[i].field' throughout instead of through
 * a local pointer changes nothing at all: same 405 bytes, same 194 instructions,
 * the same 58 ranges. GCC canonicalises the two spellings, as round 113 found in
 * a different function. The pointer form is kept because it reads better.
 */
/*
 * ROUND 508 MEASUREMENTS. 408 bytes against the image's 408 -- the size is
 * exact and all four calls match the image in target and in count, which
 * cfg.py had to supply because callcmp cannot read the image side of a
 * file-local static (round 508 taught it to say so rather than report every
 * target as differing).
 *
 * 272 of the 408 bytes differ, and the divergence has a clean boundary: the
 * first loop agrees instruction for instruction and everything from 0x7da0
 * on does not. Round 577 found that the second loop WAS a different shape:
 * the image leaves it after one report (see the break below), and this source
 * carried on to the next due entry. Beyond that, what the loop shows is
 * register pressure -- this build emits `tstorer r7, [sp, #0]', a spill the
 * image does not need, and hoists a constant 255 into r8 that the image
 * never forms. The 255 is this build computing `zcl_seqNum - 1' as a u8
 * add of 255 where the image subtracts 1.
 *
 * MEASURED AND REJECTED, so it is not tried again: computing the reload
 * into a local instead of writing the field and reading it straight back --
 *
 *     u32 ms = pEntry->maxInterval * 1000;
 *     if(ms == 0){ ms = 3600000; }
 *     pEntry->reportCntMs = ms;
 *
 * That is the obvious application of round 63's lever, which the third loop
 * below documents and which genuinely fixed the third loop. Here it makes
 * the function 384 bytes with 335 differing: SMALLER than the image and
 * MORE different, so the write-then-read-back is what the vendor compiled.
 * The lever is real and it is not universal.
 *
 * Round 586: unlikely() on the count-reached-zero test (276 differing to
 * 251, still 408 bytes) puts the reload path out of line as the image has
 * it. What is left in the second loop is its rotation: the image enters at
 * the head by a jump and keeps the `reportsLeft = 1' arm falling into the
 * latch; this build does neither. Measured without further gain: likely()
 * or unlikely() on the reportsLeft test (258, 251), the arms swapped (251).
 * Round 587: a greedy search over the nineteen pEntry accesses, each by
 * index or through the pointer (single and paired toggles), finds one byte
 * (the third loop's `used' by index, 250) and nothing more; not taken.
 * Remaining difference is compiler-only (round 590): duplication: the same
 * calls, accesses and constants, some duplicated or merged (image repeats mov
 * #0; ours repeats shftr #24).
 */
s32 reportAttrTimerCb(void *arg)
{
	u32 elapsed = swTimerInterval(arg);

	for(u8 i = 0; i < ZCL_REPORTING_TABLE_NUM; i++){
		reportCfgInfo_t *pEntry = &reportingTab.reportCfgInfo[i];
		if(pEntry->used){
			if(pEntry->reportCntMs > elapsed){
				pEntry->reportCntMs -= elapsed;
			}else{
				pEntry->reportCntMs = 0;
			}
		}
	}

	for(u8 i = 0; i < ZCL_REPORTING_TABLE_NUM; i++){
		reportCfgInfo_t *pEntry = &reportingTab.reportCfgInfo[i];
		/* unlikely(): the image's block order, see the header. */
		if(pEntry->used && unlikely(pEntry->reportCntMs == 0)){
			pEntry->reportCntMs = pEntry->maxInterval * 1000;
			if(pEntry->reportCntMs == 0){
				pEntry->reportCntMs = 3600000;
			}

			if(pEntry->reportsLeft){
				pEntry->reportsLeft--;
				reportAttr(pEntry);
				pEntry->lastSeqNum = zcl_seqNum - 1;
				pEntry->reportCntMs = (drv_u32Rand() & 127) + 100;
				/*
				 * One report per tick. The image falls from the reload
				 * at 0x7e66 straight into the minimum search at 0x7e68;
				 * any other due entry waits for the next tick, which the
				 * 100..227 ms reload schedules. Without this break
				 * (missing until round 577) every due entry reported in
				 * the same tick.
				 */
				break;
			}else{
				pEntry->reportsLeft = 1;
			}
		}
	}

	u32 next = 0xFFFFFFFF;
	for(u8 i = 0; i < ZCL_REPORTING_TABLE_NUM; i++){
		reportCfgInfo_t *pEntry = &reportingTab.reportCfgInfo[i];
		/* Read once into a local. It reads no better than the obvious
		 * `next > pEntry->reportCntMs', but it is what the firmware was
		 * compiled from: with the field read twice the function comes out 416
		 * bytes, with it read once it comes out 408 -- the firmware's exact
		 * size. Reading an unaligned u32 is four instructions here, so where
		 * the source puts the read decides the register pressure. */
		u32 cnt = pEntry->reportCntMs;
		if(pEntry->used && (next > cnt)){
			next = cnt;
		}
	}

	if(next == 0){
		next = (drv_u32Rand() & 127) + 100;
	}

	return next;
}

/* The staggering applied the first time an entry is started: 2887..6981 ms. */
#define REPORT_START_JITTER_BASE   2886
#define REPORT_START_JITTER_MASK   0xfff

/* How often the reporting timer runs. */
#define REPORT_TICK_MS             100

/*
 * Stop the attribute-reporting tick. app_task calls it, so it is never inlined
 * away despite being one call.
 *
 * The dispatch table refers to a distinct nine-byte timer object. Its storage
 * is defined with the other Tuya timers in app_timer_data.c.
 */
void zcl_reportingTimerStop(void)
{
	swTimerStop(&zclReportingTimer);
}

/*
 * Arm one entry, and stagger it.
 *
 * The interval is the configured minimum in milliseconds. What makes this
 * function interesting is the second half: the first time an entry is started
 * its countdown is thrown away and replaced with a random 2887 to 6981 ms, so
 * that a device which comes up with a dozen configured attributes does not
 * report all of them in the same millisecond. lastCmdUnicast is then set to 1,
 * and every later start keeps the exact interval.
 *
 * That the same field carries an addressing mode elsewhere is not a conflict:
 * zero means "group, or broadcast, or never addressed", and an entry that has
 * never been addressed is exactly the one that should be jittered.
 *
 * The range is not a guess. The jitter is drv_u32Rand() masked to twelve bits
 * -- the firmware shifts left 20 and back -- rejected while zero, so 1..4095,
 * added to the literal 2886 at 0x7800.
 */
void reportAttrEntryStart(reportCfgInfo_t *pEntry)
{
	pEntry->reportsLeft = 1;
	pEntry->reportCntMs = pEntry->minInterval * 1000;

	if(!pEntry->lastCmdUnicast){
		u32 jitter;

		do{
			jitter = drv_u32Rand() & REPORT_START_JITTER_MASK;
		}while(jitter == 0);

		pEntry->reportCntMs = REPORT_START_JITTER_BASE + jitter;
		pEntry->lastCmdUnicast = 1;
	}

	swTimerStart(&zclReportingTimer, REPORT_TICK_MS);
}

/*
 * 0x7fa8: arm every configured entry at once. app_afterJoinCb calls it five
 * seconds after the network comes up, which is what staggers the first round of
 * reports -- reportAttrEntryStart gives each entry its random 2887-6981 ms
 * start, so a device with a dozen attributes does not report all of them in the
 * same millisecond.
 */
void reportAttrStartAll(void)
{
	u8 i;

	for(i = 0; i < ZCL_REPORTING_TABLE_NUM; i++){
		if(reportingTab.reportCfgInfo[i].used){
			reportAttrEntryStart(&reportingTab.reportCfgInfo[i]);
		}
	}
}


/*
 * 0x7ec0: walk the table and start a report for any entry whose attribute has
 * moved by more than its configured reportable change.
 *
 * As the ZCL specification has it, an analogue type (zcl_analogDataType)
 * reports when it has moved by more than the reportable change, and a discrete
 * type -- boolean, bitmap, enum, data -- reports on any change at all, since a
 * reportable change has no meaning for it. A discrete value is compared with
 * prevData directly, so only types of a fixed size that fits prevData's eight
 * bytes are checked; strings and wider types report on the interval alone
 * (and when the application calls zcl_reportAttrChanged). When a report is
 * due the current value is copied into prevData, capped at the eight bytes
 * prevData holds, and the entry is restarted so the report goes out.
 *
 * One thing to note about the failure path: when zcl_findAttribute cannot find
 * the attribute this **returns** rather than moving to the next entry, so a
 * single entry naming an attribute that no longer exists stops every later
 * entry from being checked on that pass. It is reproduced rather than fixed.
 */
void reportAttrChangeCheck(void)
{
	u8 i;

	for(i = 0; i < ZCL_REPORTING_TABLE_NUM; i++){
		reportCfgInfo_t *pEntry = &reportingTab.reportCfgInfo[i];
		zclAttrInfo_t *pAttrEntry;
		u16 len;
		bool changed;

		if(!pEntry->used){
			continue;
		}

		pAttrEntry = zcl_findAttribute(pEntry->endPoint, pEntry->clusterID,
		                               pEntry->attrID);
		if(!pAttrEntry){
			return;
		}

		len = zcl_getAttrSize(pAttrEntry->type, pAttrEntry->data);

		if(zcl_analogDataType(pAttrEntry->type)){
			changed = reportableChangeValueChk(pAttrEntry->type,
			                                   pAttrEntry->data,
			                                   pEntry->prevData,
			                                   pEntry->reportableChange);
		}else if(zcl_getDataTypeLen(pAttrEntry->type) != 0 &&
		         len <= REPORTABLE_CHANGE_MAX_ANALOG_SIZE){
			changed = (memcmp(pEntry->prevData, pAttrEntry->data, len) != 0);
		}else{
			continue;
		}

		if(changed){
			if(len > REPORTABLE_CHANGE_MAX_ANALOG_SIZE){
				len = REPORTABLE_CHANGE_MAX_ANALOG_SIZE;
			}
			memcpy(pEntry->prevData, pAttrEntry->data, len);
			reportAttrEntryStart(pEntry);
		}
	}
}

/*
 * 0x7818: bring the reporting table up. Read it back from NV, and if that fails
 * start from nothing -- zero the count and clear all sixteen entries.
 *
 * The clear only runs on failure. A successful load has already filled the
 * table, and wiping it afterwards would throw away exactly what was just read.
 */
void zcl_reportingTabInit(void)
{
	u8 i;

	if(zcl_reportingTabLoad()){
		reportingTab.reportNum = 0;

		for(i = 0; i < ZCL_REPORTING_TABLE_NUM; i++){
			zcl_reportCfgInfoEntryClear(&reportingTab.reportCfgInfo[i]);
		}
	}
}

/*
 * 0x7844: how many entries are actually going to report.
 *
 * An entry counts only if it is in use *and* its maximum interval is not
 * 0xFFFF. The ZCL specification gives that value the meaning "do not report on
 * a timer", so an entry set to it is configured but dormant, and this is the
 * distinction between the table's occupancy and its activity. reportNum is
 * checked first as a cheap way out when nothing is configured at all.
 */
u8 reportAttrActiveNumGet(void)
{
	u8 num = 0;
	u8 i;

	if(reportingTab.reportNum){
		for(i = 0; i < ZCL_REPORTING_TABLE_NUM; i++){
			if(reportingTab.reportCfgInfo[i].used &&
			   (reportingTab.reportCfgInfo[i].maxInterval != 0xffff)){
				num++;
			}
		}
	}

	return num;
}

/*
 * 0x7fe0: an attribute has changed, so bring its report forward.
 *
 * The search matches on all four of endpoint, cluster and attribute, and stops
 * at the **first** entry that matches -- it returns after starting one, rather
 * than continuing through the table. Duplicate configurations for the same
 * attribute would therefore only have their first entry restarted, though
 * zcl_scene_addEntry's equivalent lookup means duplicates should not arise.
 *
 * BYTE-EXACT (round 585). The match is one positive condition guarding the
 * call. Written as four `continue's it was 104 bytes against 108 with 31
 * differing: GCC took r4 as the scratch for the field loads and held the entry
 * pointer in r0 from the start, where the image uses r0 as the scratch, keeps
 * the pointer in r5 and moves it at the call (and needs a `tnop' before the
 * literal pool). The control-flow graph is the same either way -- a rotated
 * loop entered by a jump into the body, four exits to the increment -- and the
 * register choice follows the spelling of the test, not the counter's type
 * (u8, s8, u16 and int all gave 104) or where `pEntry' is declared.
 */
void zcl_reportAttrChanged(u8 endpoint,
                                        u16 clusterId, u16 attrId)
{
	u8 i;

	for(i = 0; i < ZCL_REPORTING_TABLE_NUM; i++){
		reportCfgInfo_t *pEntry = &reportingTab.reportCfgInfo[i];

		if(pEntry->used && pEntry->endPoint == endpoint
		   && pEntry->clusterID == clusterId && pEntry->attrID == attrId){
			reportAttrEntryStart(pEntry);
			return;
		}
	}
}
