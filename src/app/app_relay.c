/*
 * app_relay.c -- driving the output relay and the indicator.
 *
 * The relay is on port D bit 2. Telink encodes a pin as (group << 8) | mask, so
 * 0x304 is group 3 -- PD -- with bit 2 set.
 *
 * Only the pin is driven here. Saving the new state, so that a plug remembers
 * whether it was on across a power cut, is requested by app_onOffSet, and only
 * when the state actually changes: start-up re-applies the stored state through
 * the same path, and a repeated command must not cost a flash write.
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
#include "app_output.h"
#include "gpio_out.h"

#define GPIO_RELAY   0x304      /* PD2 */


/* Drive the relay pin: high is on. */
void app_relaySet(u8 on)
{
	if(on){
		gpio_setHigh(GPIO_RELAY);
	}else{
		gpio_setLow(GPIO_RELAY);
	}
}

/* The indicator is channel 1 of the output table. */
#define OUTPUT_INDICATOR  1


/* Switch the indicator (output channel 1) on or off. */
void app_indicatorSet(u8 on)
{
	app_outputSet(OUTPUT_INDICATOR, on);
}
