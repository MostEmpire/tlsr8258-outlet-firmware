/*
 * app_output.c -- setting one output channel directly.
 *
 * The plug drives its outputs through a small table rather than by calling GPIO
 * code directly: two channels, each carrying the action to run for on and for
 * off. That is why app_indicatorSet does not touch a pin -- it names channel 1
 * and lets the table decide what that means.
 *
 * A channel with a blink pattern in progress is left alone: `count' non-zero
 * means the blink timer owns the output, and a direct set would fight it.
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


/* channel is an int, not a u8: the firmware neither narrows it on entry nor
 * compares it unsigned -- it uses a signed `jle' against 1. */
void app_outputSet(int channel, u8 on)
{
	appBlinkChannel_t *c;

	if(channel > OUTPUT_CHANNELS - 1){
		return;
	}
	c = &appBlinkChannels[channel];

	/* A blink pattern owns the output while it runs. */
	if(c->count){
		return;
	}

	/* The action is fetched before the state is written -- that is the order
	 * the firmware uses, and it decides which arm falls through. */
	if(!on){
		void (*fn)(void) = c->fns.offFn;
		c->state = 0;
		if(fn){
			fn();
		}
	}else{
		void (*fn)(void) = c->fns.onFn;
		c->state = 1;
		if(fn){
			fn();
		}
	}
}
