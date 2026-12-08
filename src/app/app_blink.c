/*
 * app_blink.c -- the channel-0 blink entry point.
 *
 * Its own translation unit: the body is one call and GCC would inline it into
 * any caller that could see it, where the firmware calls it.
 *
 * Channel 0 drives LED blink patterns; app_indicatorSet drives channel 1.
 * The two channels share the physical PB1 LED (see app_led_tables.c).
 *
 * All three wrappers are here together: each is a single call with channel 0
 * substituted, and the firmware calls all three rather than inlining them.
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
#include "app_output.h"

/* Start a blink pattern on channel 0: count repeats (BLINK_FOREVER for no
 * end) of onMs on and offMs off. */
void app_blinkCh0(u8 count, u16 onMs, u16 offMs)
{
	app_blinkStart(0, count, onMs, offMs);
}

void app_blinkStopCh0(void)
{
	app_blinkStop(0);
}

/* Install channel 0's action table (app_hwInit). */
void app_blinkChannelInitCh0(const appBlinkChannelFns_t *fns)
{
	app_blinkChannelInit(0, fns);
}
