/*
 * app_nwk_retry.c -- driving the pending network action.
 *
 * Split out when it did not reproduce; it belongs in app_bdb.c with the
 * callback that calls it. Public since round 545 for source linking. Byte-exact
 * since round 586 (see the function).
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
#include "app_user_timers.h"
#include "sdk_drv_hw.h"
#include "app_nwk.h"
#include "app_runtime.h"
#include "app_nwk_hooks.h"
#include "mac.h"

extern appNwkHooks_t appNwkHooks __attribute__((aligned(4))); /* alignment view: this unit sees it 4-aligned */


/*
 * Drive the pending network action.
 *
 * While the retry timer still holds a slot the action is simply queued again,
 * after a random 51 to 65 ms -- the delay is drawn until it is non-zero, so it
 * is never immediate. Once the slot has been released the action is over: the
 * application is told, and the radio is parked on channel 26.
 */
/*
 * BYTE-EXACT (round 586). Two levers: the retry as the `if' arm with the
 * parked-channel fallback as the `else' (the early-return form left the
 * jitter mask hoisted above the slot test), and a (u16) cast on
 * drv_u32Rand() before masking -- the same value -- for the image's operand
 * order in the `and'. Rounds 206/280 had measured the mask spellings only.
 */
void app_nwkActionRetry(void)
{
	u32 delayMs;

	if(appNwkPendingAction == 0){
		return;
	}

	if(appRetryTimerSlot != APP_TIMER_SLOT_NONE){
		do{
			/* (u16): the image's register copy of the random word */
			delayMs = (u16)drv_u32Rand() & NWK_RETRY_JITTER_MASK;
		}while(delayMs == 0);

		app_userTimerAddOneShot(appNwkPendingAction, delayMs + NWK_RETRY_BASE_MS);
	}else{
		if(appNwkHooks.onSteerTimeout){
			appNwkHooks.onSteerTimeout();
		}
		tl_zbMacChannelSet(NWK_PARK_CHANNEL);
	}
}
