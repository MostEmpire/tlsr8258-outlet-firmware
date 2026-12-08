/*
 * app_nwk_hooks.c -- what the plug does about the network.
 *
 * app_nwkHooksInstall builds the eight-slot block app_nwkHooksSet copies into
 * appNwkHooks, and registers the ZDO callback table at the same time. Every
 * function above it is one of those two tables' entries, which is how they were
 * identified: by their slot, not by reading them.
 *
 * The LED carries all of the user-visible state. Continuous blinking means
 * "trying to join", three slow blinks means "gave up", and steady means joined.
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
#include "sdk_ev_timer.h"
#include "sdk_ota.h"
#include "app_meter.h"
#include "app_onoff.h"
#include "app_output.h"
#include "app_rf.h"
#include "app_time.h"
#include "app_ota.h"
#include "app_hal.h"           /* app_reboot */
#include "zb_api_fns.h"

#define STEER_BLINK_MS       500
#define STEER_TIMEOUT_BLINKS   3

#define TIME_SYNC_MS        1000
#define AFTER_JOIN_MS       5000
#define REBOOT_DELAY_MS     1000

/* The calibration pass: switch the reference load on and blink slowly. */
#define CALIB_BLINK_MS      1500

/* Where the production jig transmits. */
#define PROBE_CHANNEL         11

#include "app_nwk_hooks.h"
#include "zcl_reporting.h"
#include "mac.h"


/* ota.h */
#define OTA_EVT_START     0
#define OTA_EVT_COMPLETE  2

/* How long to wait before asking for the next image. */
#define OTA_QUERY_RETRY_S 30


/*
 * zigbee/zbapi/zb_api.h. Ten callbacks; this device installs four of them and
 * leaves the rest null, which zb_zdoCbRegister tolerates -- the ZDO checks each
 * pointer before calling it.
 */
#include "zdo_callbacks.h"

/* Deliberately NOT bdb_zdo_start_cnf.h's typed prototype: this unit has always
 * declared it `void (void *)' to fit the callback slot, and the image carries
 * that per-unit divergence (tools/verify.py EXPECTED_PROTOS). Round 581 kept
 * it local. */
void bdb_zdoStartDevCnf(void *p);

/* zdpLeaveIndCb. Nothing to do; the confirm carries the decision. */
void app_zdoLeaveIndCb(void *p)
{
}

/* zdpNwkUpdateIndCb. Accept every update. */
u8 app_zdoNwkUpdateIndCb(void *p)
{
	return 1;
}

/* Steering gave up: three slow blinks. */
void app_nwkOnSteerTimeout(void)
{
	app_blinkCh0(STEER_TIMEOUT_BLINKS, STEER_BLINK_MS, STEER_BLINK_MS);
}

/* Steering started: blink until it ends. */
void app_nwkOnSteerStart(void)
{
	app_blinkCh0(BLINK_FOREVER, STEER_BLINK_MS, STEER_BLINK_MS);
}


/*
 * On a network. Stop the blink, start asking for the time, and queue the work
 * that has to wait until the network has settled. Both hooks below expand it.
 */
static inline __attribute__((always_inline)) void app_nwkOnline(void)
{
	app_blinkStopCh0();
	app_timeSyncTimerStart(TIME_SYNC_MS);
	ev_timer_taskPost(app_afterJoinCb, 0, AFTER_JOIN_MS);
}

/* Commissioning has just put the plug on a network. */
void app_nwkOnCommissioned(void)
{
	app_nwkOnline();
}

/*
 * Started up already on a network. The same as app_nwkOnCommissioned; they are
 * two hook slots, so both have to exist, and the image has two copies.
 */
void app_nwkOnStartJoined(void)
{
	app_nwkOnline();
}

/* zdpLeaveCnfCb. A leave that was not rejected means restart. */
void app_zdoLeaveCnfCb(void *p)
{
	if(((u8 *)p)[8] == 0){
		ev_timer_taskPost(appRebootTimerCb, 0, REBOOT_DELAY_MS);
	}
}

/*
 * The start confirm goes straight to BDB rather than through the application:
 * commissioning owns what happens when the network comes up, and the
 * application learns about it from the BDB commissioning callback instead.
 */
const zdo_appIndCb_t appZdoCbTbl __attribute__((aligned(4))) = {
	bdb_zdoStartDevCnf,
	0,
	0,
	app_zdoLeaveIndCb,
	app_zdoLeaveCnfCb,
	app_zdoNwkUpdateIndCb,
	0,
	0,
	0,
	0,
};

/*
 * Five seconds after joining. Reporting is armed here rather than at the join
 * itself so the entries' random first delays land after the network has
 * finished settling.
 */
s32 app_afterJoinCb(void *arg)
{
	reportAttrStartAll();
	app_timeSyncTimerStart(TIME_SYNC_MS);
	return -1;
}

/*
 * Started up with no network. A plug that has not been calibrated is on the
 * production line: it switches the reference load on and blinks slowly so the
 * meter has something to measure. A calibrated one parks on channel 11 and
 * listens for the jig instead.
 */
void app_nwkOnStartUnjoined(void)
{
	if(app_meterIsUncalibrated()){
		app_onOffSet(1);
		app_blinkCh0(BLINK_FOREVER, CALIB_BLINK_MS, CALIB_BLINK_MS);
	}else{
		tl_zbMacChannelSet(PROBE_CHANNEL);
		app_rfProbeStart();
	}
}

/*
 * Install the application's network hooks (app_nwkHooksSet) and the ZDO
 * callback table, from user_app_init. The formation, join-failed and unused
 * slots are left null.
 */
void app_nwkHooksInstall(void)
{
	appNwkHooks_t hooks;

	/* The three unused slots are cleared first; the firmware emits one zero
	 * and three stores before it touches any of the pointers. */
	hooks.onFormationDone = 0;
	hooks.unusedCallback = 0;
	hooks.onJoinFailed = 0;

	hooks.onStartUnjoined = app_nwkOnStartUnjoined;
	hooks.onStartJoined = app_nwkOnStartJoined;
	hooks.onSteerStart = app_nwkOnSteerStart;
	hooks.onCommissioned = app_nwkOnCommissioned;
	hooks.onSteerTimeout = app_nwkOnSteerTimeout;

	app_nwkHooksSet(&hooks);
	zb_zdoCbRegister((void *)&appZdoCbTbl);
}

/*
 * Restart the chip (app_reboot, app_hal.h), REBOOT_DELAY_MS after a leave that
 * was not rejected (app_zdoLeaveCnfCb). Nothing after the reset runs; the -1
 * is only there because the timer expects a value.
 */
s32 appRebootTimerCb(void *arg)
{
	app_reboot();
	return -1;
}

/*
 * ota_callBack_t.processMsgCbFunc. Only the completion matters: a non-zero
 * status means the transfer failed, so another query is scheduled; a zero
 * status means the image is in place and the chip is restarted into it.
 */
void app_otaProcessMsgCb(u8 evt, u8 status)
{
	if(evt == OTA_EVT_START){
		return;
	}

	if(evt == OTA_EVT_COMPLETE){
		/* Tested for success, not for failure: that is what keeps the
		 * retry inline the way the firmware has it. */
		if(status == 0){
			ota_mcuReboot();
		}else{
			ota_queryStart(OTA_QUERY_RETRY_S);
		}
	}
}
