/*
 * app_led_tables.c -- the two blink-channel function tables, as data.
 *
 * app_hwInit copies these into stack structs and hands the copies to
 * app_blinkChannelInitCh0 and app_blinkChannelInit, which copy them again into
 * the channels. Two copies of a four-word table looks wasteful and is what the
 * firmware does; the tables themselves are constants in flash and this is them.
 *
 * Channel 0 is the LED and has all four entries. Channel 1 is the indicator and
 * has neither an init nor a done handler -- it is driven on and off and nothing
 * needs to happen at either end of a sequence -- so those two slots are null,
 * which is what the two zero words at 0x2d194 and 0x2d1a0 are.
 *
 * Reconstructed as C rather than left carved because they are ordinary
 * initialised data: naming the six functions is all it takes, and the byte
 * comparison confirms the order.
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


const appBlinkChannelFns_t appLedBlinkChannelFns __attribute__((aligned(4))) = {
	app_ledInit,
	app_ledBlinkOn,
	app_ledBlinkOff,
	app_ledBlinkDone,
};

const appBlinkChannelFns_t appLedIndicatorChannelFns __attribute__((aligned(4))) = {
	0,
	app_ledIndicatorOn,
	app_ledIndicatorOff,
	0,
};
