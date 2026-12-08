/*
 * app_nwk.c -- the plug's commissioning attempts.
 *
 * One pending action is held in appNwkPendingAction and re-run until it either
 * succeeds or the timer that bounds it expires. The action itself is one of two
 * functions here; everything else is the machinery around them.
 *
 * The interesting part is the channel policy in app_nwkSteerAction. Every
 * attempt is counted, and three attempts in four scan only the four BDB primary
 * channels; the fourth scans all sixteen. A full scan is much slower, so this
 * finds the common case quickly without ever giving up on the others.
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
#include "app_nwk.h"
#include "app_user_timers.h"
#include "app_runtime.h"
#include "bdb_commissioning_start.h"
#include "zb_api_fns.h"

/* bdb.h. The second is every 802.15.4 channel, 11 through 26. */
#define BDBC_TL_PRIMARY_CHANNEL_SET    0x02108800
#define BDBC_ALL_CHANNEL_SET           0x07fff800

/* bdb_networkTouchLinkStart's role argument. */
#define TOUCHLINK_ROLE                 2

#include "app_nwk_hooks.h"
#include "aps_channel.h"

extern appNwkHooks_t appNwkHooks __attribute__((aligned(4))); /* alignment view: this unit sees it 4-aligned */


/*
 * The timer that bounds an attempt. It releases its own slot, and only reports
 * the timeout for touchlink -- network steering has BDB's own failure callback
 * for that, so telling the application twice would be wrong.
 */
s32 app_nwkActionTimeoutCb(void *arg)
{
	app_userTimerStop(appRetryTimerSlot);
	appRetryTimerSlot = APP_TIMER_SLOT_NONE;

	if(appNwkPendingAction == app_nwkTouchLinkAction){
		if(appNwkHooks.onSteerTimeout){
			appNwkHooks.onSteerTimeout();
		}
	}
	return -1;
}

/* The touchlink pending action: start touchlink as target. One shot. */
s32 app_nwkTouchLinkAction(void)
{
	bdb_networkTouchLinkStart(TOUCHLINK_ROLE);
	return -1;
}

/*
 * One network-steering attempt. Nothing to do once we are on a network; the
 * attempt counter otherwise decides how wide to scan.
 */
s32 app_nwkSteerAction(void)
{
	u8 attempt;

	if(zb_isDeviceJoinedNwk()){
		return -1;
	}

	attempt = appNwkSteerAttempt + 1;
	appNwkSteerAttempt = attempt;

	/* Tested for the fourth attempt, not against it: that is what keeps the
	 * common primary-channel call inline the way the firmware has it. */
	if((attempt & 3) == 0){
		zb_apsChannelMaskSet(BDBC_ALL_CHANNEL_SET);
	}else{
		zb_apsChannelMaskSet(BDBC_TL_PRIMARY_CHANNEL_SET);
	}

	bdb_networkSteerStart();
	return -1;
}

/*
 * Arm the bounding timer for the pending action and run it once immediately.
 * The slot is kept between attempts, so a second call restarts the existing
 * timer rather than taking another slot.
 */
void app_nwkActionArm(u32 seconds)
{
	if(appRetryTimerSlot != APP_TIMER_SLOT_NONE){
		app_userTimerStart(appRetryTimerSlot, app_nwkActionTimeoutCb,
		                   seconds * 1000);
	}else{
		appRetryTimerSlot = app_userTimerAddRepeating(app_nwkActionTimeoutCb,
		                                              seconds * 1000);
	}

	zb_apsChannelMaskSet(BDBC_TL_PRIMARY_CHANNEL_SET);
	app_nwkActionRetry();

	if(appNwkHooks.onSteerStart){
		appNwkHooks.onSteerStart();
	}
}

/* Start network steering, bounded by a timer of the given seconds. */
void app_nwkSteerStart(u32 seconds)
{
	appNwkPendingAction = app_nwkSteerAction;
	app_nwkActionArm(seconds);
}
