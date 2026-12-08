/*
 * app_hw_init.c -- bringing the board up.
 *
 * The order matters and is worth reading as a whole: the software timers first,
 * because everything below schedules something; then the two LED channels; then
 * the button; then the metering front end and its calibration; then the
 * schedule tables, which are given the three on/off actions; and finally the
 * Basic cluster strings.
 *
 * The two channel tables are copied onto the stack before being installed.
 * app_blinkChannelInit copies them again into the channel itself, so the stack
 * copies are pure indirection -- but they are what the firmware does, and the
 * pin setup hook inside the first table is what configures every pin the board
 * uses.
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
#include "app_init.h"
#include "app_oem.h"
#include "app_onoff.h"
#include "app_persistence.h"
#include "app_time.h"
#include "app_meter.h"
#include "app_output.h"
#include "app_button.h"
#include "sw_timer.h"
#include "app_schedule.h"
#include "app_hal.h"                /* BUTTON_PIN */

#define BUTTON_IDLE_LEVEL  1       /* pulled up, so idle is high */
#define BUTTON_INDEX       0


/*
 * Bring the board up, from user_init: the software timers on clock_ms, the two
 * LED channels (channel 0's setup hook configures every pin), the button, the
 * metering front end and its stored calibration, the schedule tables with
 * their three on/off actions, and the Basic cluster strings.
 */
void app_hwInit(void)
{
	appBlinkChannelFns_t blink;
	appBlinkChannelFns_t indicator;

	swTimerInit(clock_ms);

	blink = appLedBlinkChannelFns;
	indicator = appLedIndicatorChannelFns;

	app_blinkChannelInitCh0(&blink);
	app_blinkChannelInit(1, &indicator);

	app_buttonRegister(BUTTON_INDEX, BUTTON_PIN, BUTTON_IDLE_LEVEL,
	                   &appButtonCallbacks);

	app_meterInit(app_meterResult);
	app_meterCalibLoad();

	app_scheduleInit(app_onOffApply, app_onOffSetCb, app_onOffTurnOff);

	app_setNamesFromOem();
}
