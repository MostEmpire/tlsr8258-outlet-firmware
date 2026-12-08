/*
 * app_button_actions.c -- what the button does.
 *
 * These are four of the six pointers in appButtonCallbacks, the block
 * app_hwInit registers. The other two are app_buttonClickTimerStop on press and
 * app_buttonClickCounted on release, which together turn a run of presses into
 * a click count; see app_button.c.
 *
 * Read as a whole the gesture set is:
 *
 *   short press          toggle the output, unless the plug is uncalibrated
 *   four clicks          clear the button lock (app_buttonClickTimeoutCb)
 *   held five seconds    blink slowly to say the long press has registered
 *   released after that  factory reset if joined, otherwise start commissioning
 *   held ten seconds     swap the OEM identity (app_buttonOnHoldTick)
 *
 * The short press refusing to switch while uncalibrated is deliberate: during
 * the factory check the plug is sitting on a reference load, and a stray press
 * would take the load away mid-measurement.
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
#include "app_button.h"
#include "app_meter.h"
#include "app_nwk.h"
#include "app_onoff.h"
#include "app_output.h"
#include "zb_api_fns.h"

#define HOLD_BLINK_MS      800
#define HOLD_BLINK_FOREVER 255

/* Five seconds down: blink until something stops it. */
void app_buttonOnHoldThreshold(void)
{
	app_blinkCh0(HOLD_BLINK_FOREVER, HOLD_BLINK_MS, HOLD_BLINK_MS);
}

/*
 * Released after five seconds. On a network that means leave it; off one it
 * means go looking for one. The held time is not used -- reaching this callback
 * at all is what the firmware acts on.
 */
void app_buttonOnLongPress(u16 heldMs)
{
	if(zb_isDeviceJoinedNwk()){
		zb_factoryReset();
	}else{
		app_nwkSteerStart(NWK_STEER_SECONDS);
	}
}

/* Toggle the relay, except on an uncalibrated plug, where the relay drives the
 * calibration load. heldMs is not used. */
void app_buttonOnShortPress(u16 heldMs)
{
	if(!app_meterIsUncalibrated()){
		app_onOffToggle();
	}
}
