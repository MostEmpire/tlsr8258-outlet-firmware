/*
 * app_button.c -- counting clicks and acting on a run of them.
 *
 * Every click extends a 500 ms window rather than starting a fresh one, so a
 * run of clicks is one gesture and the timer only fires once the user has
 * stopped. The callback then looks at how many arrived.
 *
 * Four clears the manufacturer attribute 0x8000 and blinks three times as
 * acknowledgement. Any other count does nothing but reset, and the timer is
 * one-shot either way -- it returns -1.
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
#include "app_button.h"
#include "app_onoff.h"
#include "app_output.h"
#include "app_timers.h"

#define CLICK_WINDOW_MS   500
#define CLICK_GESTURE     4

#define ACK_BLINKS        3
#define ACK_BLINK_MS      300


/* A short press has been counted: restart the 500 ms window that ends the run. */
void app_buttonClickCounted(void)
{
	appButtonClickCount++;
	swTimerStart(&appButtonClickTimer, CLICK_WINDOW_MS);
}

/* Stop the click window without acting on the count. */
void app_buttonClickTimerStop(void)
{
	swTimerStop(&appButtonClickTimer);
}

/* The click window has closed: four clicks clear attribute 0x8000 and blink
 * three times; any count is then reset. One-shot. */
s32 app_buttonClickTimeoutCb(void *arg)
{
	if(appButtonClickCount == CLICK_GESTURE){
		app_onOffMfgAttr8000Clear();
		app_blinkCh0(ACK_BLINKS, ACK_BLINK_MS, ACK_BLINK_MS);
	}
	appButtonClickCount = 0;
	return -1;
}
