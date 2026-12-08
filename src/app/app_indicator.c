/*
 * app_indicator.c -- what the indicator does about the relay.
 *
 * Manufacturer attribute 0x8001 selects one of four behaviours, and this is the
 * function that reads it. It is also the evidence for what that attribute is:
 * nothing outside the image said so, and the switch below says it plainly.
 *
 *   0  always off
 *   1  follow the relay
 *   2  the inverse of the relay
 *   3  always on
 *
 * Anything else leaves the indicator alone.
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
#include "app_attributes.h"

#define INDICATOR_OFF        0
#define INDICATOR_FOLLOW     1
#define INDICATOR_INVERSE    2
#define INDICATOR_ON         3

extern appOnOffAttrs_t appOnOffAttrs __attribute__((aligned(4)));


/*
 * Set the indicator (output channel 1) from the relay state and the
 * indicatorMode attribute (0x8001): off, follow, inverse or on. Called from
 * the on/off path and when a blink pattern ends.
 */
void app_indicatorUpdate(void)
{
	u8 mode = appOnOffAttrs.indicatorMode;

	switch(mode){
		case INDICATOR_FOLLOW:
			app_indicatorSet(appOnOffAttrs.onOff);
			break;
		case INDICATOR_OFF:
			app_indicatorSet(0);
			break;
		case INDICATOR_INVERSE:
			app_indicatorSet(!appOnOffAttrs.onOff);
			break;
		case INDICATOR_ON:
			app_indicatorSet(1);
			break;
		default:
			break;
	}
}
