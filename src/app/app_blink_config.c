/*
 * app_blink_config.c -- installing the driver for one output channel.
 *
 * This is what fills in the table app_outputSet and the blink tick read. The
 * caller hands over a 16-byte block of four function pointers, which is copied
 * verbatim onto the head of the channel, and everything after it -- the blink
 * timing and the running state -- is cleared.
 *
 * The first of the four pointers is not an output action but the channel's own
 * setup hook: once the table entry is in place the function calls it. That is
 * where a channel gets its pin configured, which is why
 * app_relaySet and the indicator can be pure table entries that touch no
 * hardware setup of their own.
 *
 * Its own translation unit, and it has to be: the indirect call through the
 * hook needs the `tjex r3' thunk, and the thunk the firmware emits sits between
 * this function and app_blinkCh0, which is separately compiled.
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


/* channel is an int for the same reason as in app_outputSet: the bound is
 * tested with a signed `jle' against 1 and never narrowed on entry. */
void app_blinkChannelInit(int channel, const appBlinkChannelFns_t *fns)
{
	appBlinkChannel_t *c;

	if(channel > OUTPUT_CHANNELS - 1){
		return;
	}
	c = &appBlinkChannels[channel];

	/* A struct assignment, not memcpy(c, fns, 16). Both lower to the same
	 * call to memcpy, but they do not schedule the same: written as an
	 * explicit call, GCC loads the table base after computing the channel
	 * offset and nine bytes come out wrong. This is a source-shape signal in
	 * its own right -- the copy is an assignment in the original. */
	c->fns = *fns;

	c->offMs = 0;
	c->onMs = 0;
	c->phase = 0;
	c->count = 0;
	c->state = 0;
	c->ticksLeft = 0;

	if(c->fns.initFn){
		c->fns.initFn();
	}
}
