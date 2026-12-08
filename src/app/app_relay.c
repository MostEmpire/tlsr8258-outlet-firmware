/*
 * app_relay.c -- driving the output and remembering that it moved.
 *
 * The relay is on port D bit 2. Telink encodes a pin as (group << 8) | mask, so
 * 0x304 is group 3 -- PD -- with bit 2 set.
 *
 * Setting the pin is only half of it: every change also raises the save
 * request, so the new state reaches NV through the 200 ms coalescing timer in
 * app_save.c. That is why a plug remembers whether it was on across a power
 * cut, and it is done here rather than in app_onOffSet because this is the
 * point where the output actually moves.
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
#include "app_state.h"
#include "gpio_out.h"

#define GPIO_RELAY   0x304      /* PD2 */


void app_relaySet(u8 on)
{
	if(on){
		gpio_setHigh(GPIO_RELAY);
	}else{
		gpio_setLow(GPIO_RELAY);
	}
	appState.savePending = 1;
}

/* The indicator is channel 1 of the output table. */
#define OUTPUT_INDICATOR  1


/* Switch the indicator (output channel 1) on or off. */
void app_indicatorSet(u8 on)
{
	app_outputSet(OUTPUT_INDICATOR, on);
}
