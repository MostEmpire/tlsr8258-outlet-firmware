/*
 * app_led.c -- the actions behind the LED's two output channels.
 *
 * There is one LED, on PB1, and it is active low: the "on" action drives the
 * pin low. It is driven through two of appBlinkChannels rather than one, and
 * app_hwInit installs a separate four-pointer table for each -- channel 0 for
 * blink patterns, with a setup hook and an end-of-pattern hook, and channel 1
 * for steady indication, with neither.
 *
 * That is why the on and off actions appear twice here with identical bodies.
 * They are two pairs of functions, each pair reached only through its own
 * table, so both have to exist as distinct addresses.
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
#include "app_hal.h"
#include "app_output.h"
#include "zb_api_fns.h"
#include "gpio_out.h"

/* The pin map (LED_PIN, BUTTON_PIN, ...) is app_hal.h's. */

/* gpio.h */
#define PM_PIN_PULLUP_10K  3


/* Channel 0's off action: the LED is active low, so the pin goes high. */
void app_ledBlinkOff(void)
{
	gpio_setHigh(LED_PIN);
}

/* Channel 1's off action, the same pin write as app_ledBlinkOff. */
void app_ledIndicatorOff(void)
{
	gpio_setHigh(LED_PIN);
}

/* Channel 0's on action: drive the LED pin low. */
void app_ledBlinkOn(void)
{
	gpio_setLow(LED_PIN);
}

/*
 * Run when a blink pattern on channel 0 finishes. The indicator is recomputed
 * first, and then the LED is left showing whether the plug is on a network --
 * lit once joined, dark while it is not.
 */
void app_ledBlinkDone(void)
{
	app_indicatorUpdate();

	if(zb_isDeviceJoinedNwk()){
		app_ledBlinkOn();
	}else{
		app_ledBlinkOff();
	}
}

/* Channel 1's on action, the same pin write as app_ledBlinkOn. */
void app_ledIndicatorOn(void)
{
	gpio_setLow(LED_PIN);
}

/*
 * The channel 0 setup hook, run once by app_blinkChannelInit.
 *
 * It configures every pin the board uses, not just the LED -- the LED channel
 * happens to be the first thing initialised, so its hook was a convenient place
 * to put the rest. The LED is set up twice; the second call is redundant and is
 * reproduced because the firmware makes it.
 *
 * The three inputs are pulled up: the button idles high, and the metering chip
 * drives its two outputs actively.
 */
void app_ledInit(void)
{
	app_gpioSetupOutput(LED_PIN, 1);
	app_gpioSetupOutput(LED_PIN, 1);

	app_gpioSetupInput(BUTTON_PIN, PM_PIN_PULLUP_10K);
	app_gpioSetupInput(METER_CF_PIN, PM_PIN_PULLUP_10K);
	app_gpioSetupInput(METER_CF1_PIN, PM_PIN_PULLUP_10K);

	app_gpioSetupOutput(RELAY_PIN, 0);
	app_gpioSetupOutput(METER_SEL_PIN, 0);
}
