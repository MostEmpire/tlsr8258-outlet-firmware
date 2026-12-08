/*
 * app_identify.c -- the Identify cluster's timer.
 *
 * The handle is a plain pointer in SRAM, so stopping the timer means testing it
 * before cancelling: ev_timer_taskCancel takes the address of the handle and
 * clears it, and calling it on a handle that was never posted would cancel
 * whatever the null pointer happens to name.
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
#include "sdk_bdb.h"
#include "sdk_ev_timer.h"
#include "sdk_zcl_clusters.h"   /* zcl_identifyCmd_t, zcl_identifyRspCmd_t */
#include "app_output.h"
#include "app_zcl.h"
#include "app_attributes.h"
#include "app_runtime.h"
#include "app_zcl_tables.h"

/* One second per tick, which is what the attribute counts in. */
#define IDENTIFY_TICK_MS  1000

/* zclIncomingAddrInfo_t comes from zcl_types.h, via app_zcl_tables.h. */
#include "bdb_commission.h"     /* findBindDst_t */

/* zcl_identify.h */
#define ZCL_CMD_IDENTIFY              0x00
#define ZCL_CMD_IDENTIFY_QUERY_RSP    0x00
#define ZCL_CMD_TRIGGER_EFFECT        0x40

#define IDENTIFY_EFFECT_BLINK          0x00
#define IDENTIFY_EFFECT_BREATHE        0x01
#define IDENTIFY_EFFECT_OKAY           0x02
#define IDENTIFY_EFFECT_CHANNEL_CHANGE 0x0b
#define IDENTIFY_EFFECT_FINISH         0xfe
#define IDENTIFY_EFFECT_STOP           0xff


/* Cancel the identify countdown, if it is running. */
void app_identifyTimerStop(void)
{
	if(appIdentifyTimer){
		ev_timer_taskCancel(&appIdentifyTimer);
	}
}

/* Counts the attribute down once a second and stops itself when it reaches
 * zero, clearing the handle so app_bdbIdentifyCb knows to post a fresh one. */
s32 app_identifyTimerCb(void *arg)
{
	if(zclIdentify_identify_time != 0){
		zclIdentify_identify_time--;
		return 0;
	}

	if(appIdentifyHook){
		appIdentifyHook(0);
	}
	appIdentifyTimer = 0;
	return -1;
}

/*
 * The identify implementation, shared by the BDB callback at 0x12304 -- which
 * only narrows its arguments and forwards -- and by the ZCL command handler.
 * The endpoint and source address are not used: there is one endpoint that
 * identifies and it does not matter who asked.
 *
 * A write of zero stops the countdown outright; any other value starts it, but
 * only if it is not already running, so repeated writes extend the time rather
 * than stacking timers.
 */
void app_identifySet(u8 endpoint, u16 srcAddr, u16 identifyTime)
{
	zclIdentify_identify_time = identifyTime;

	if(appIdentifyHook){
		appIdentifyHook(identifyTime);
	}

	if(identifyTime == 0){
		app_identifyTimerStop();
		return;
	}

	if(appIdentifyTimer == 0){
		appIdentifyTimer = ev_timer_taskPost(app_identifyTimerCb, 0,
		                                     IDENTIFY_TICK_MS);
	}
}

/*
 * The Identify cluster's command handler.
 *
 * Direction decides almost everything. A command arriving in the server-to-
 * client direction is an Identify Query Response from someone else, and the
 * only thing done with it is to hand the responder to finding & binding -- and
 * only if it reported a non-zero remaining time, since a node that has stopped
 * identifying is not a candidate. Everything else is a command addressed to us.
 *
 * The effect identifiers are the standard ZCL set, and each is rendered as a
 * blink pattern on channel 0. Breathe and Finish share their timing, which is
 * why the firmware falls one into the other.
 *
 * BYTE-EXACT (round 585), and it took the SDK's own shape to get there: the
 * client-to-server commands as a `switch' on cmdId under `dirCluster == 0',
 * the query response in the `else', and both payloads read through their ZCL
 * structures. Rounds 81-282 measured seven if-chain spellings with and without
 * `__builtin_expect' and none had both the image's size and its branch sense;
 * the switch gives both with no hint. Reading the u16s as structure fields
 * rather than assembling them from bytes gives the image's load order, and the
 * responder's endpoint and address are read before the timeout test, which is
 * where the image loads them.
 */


u8 app_identifyCb(void *addressInfo, u8 cmdId, void *payload)
{
	zclIncomingAddrInfo_t *pAddrInfo = addressInfo;
	u8 *cmdPayload = payload;

	if(pAddrInfo->dirCluster == 0){
		switch(cmdId){
		case ZCL_CMD_IDENTIFY:
			app_identifySet(pAddrInfo->dstEp, pAddrInfo->srcAddr,
			                ((zcl_identifyCmd_t *)payload)->identifyTime);
			break;
		case ZCL_CMD_TRIGGER_EFFECT:
			switch(cmdPayload[0]){
				case IDENTIFY_EFFECT_BLINK:
					app_blinkCh0(1, 500, 500);
					break;
				case IDENTIFY_EFFECT_BREATHE:
					app_blinkCh0(15, 300, 700);
					break;
				case IDENTIFY_EFFECT_OKAY:
					app_blinkCh0(2, 250, 250);
					break;
				case IDENTIFY_EFFECT_CHANNEL_CHANGE:
					app_blinkCh0(1, 500, 7500);
					break;
				case IDENTIFY_EFFECT_FINISH:
					app_blinkCh0(1, 300, 700);
					break;
				case IDENTIFY_EFFECT_STOP:
					app_blinkStopCh0();
					break;
				default:
					break;
			}
			break;
		default:
			break;
		}
	}else{
		if(cmdId == ZCL_CMD_IDENTIFY_QUERY_RSP){
			/* Read ahead of the test, endpoint first: the image's order. */
			u8 srcEp = pAddrInfo->srcEp;
			u16 srcAddr = pAddrInfo->srcAddr;

			if(((zcl_identifyRspCmd_t *)payload)->timeout){
				findBindDst_t dst;

				dst.addr = srcAddr;
				dst.endpoint = srcEp;
				bdb_addIdentifyActiveEpForFB(dst);
			}
		}
	}
	return 0;
}
