/*
 * app_blink_drv.c -- starting a blink pattern on one output channel.
 *
 * The channel keeps the pattern itself -- how many repeats are left, how long
 * on, how long off -- and a 50 ms software timer walks every channel. So this
 * only has to load the pattern, assert the output once, and make sure the timer
 * is running.
 *
 * The tick count is `onMs / 50' because that timer's period is 50 ms; the
 * division is a real __udivsi3 call, since the divisor is not a power of two.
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
#include "app_timers.h"

#define BLINK_TICK_MS    50


/*
 * Start a pattern on one output channel: count repeats (BLINK_FOREVER for no
 * end) of onMs on and offMs off. The output is switched on at once and the
 * 50 ms blink timer started if it is not running. A channel number past the
 * last is ignored. The times are rounded down to whole 50 ms ticks.
 */
void app_blinkStart(int channel, u8 count, u16 onMs, u16 offMs)
{
	appBlinkChannel_t *c;
	void (*fn)(void);

	if(channel > OUTPUT_CHANNELS - 1){
		return;
	}
	c = &appBlinkChannels[channel];

	c->count = count;
	c->onMs = onMs;
	c->offMs = offMs;

	/* Assert the output immediately; the timer takes it from here. */
	fn = c->fns.onFn;
	c->state = 1;
	if(fn){
		fn();
	}

	c->phase = 1;
	c->ticksLeft = onMs / BLINK_TICK_MS;

	if(!swTimerIsRunning(&appBlinkTimer)){
		swTimerStart(&appBlinkTimer, BLINK_TICK_MS);
	}
}

/*
 * Stop a pattern: forget the counters, release the output, and tell whoever
 * asked for it that it is over.
 *
 * `state' is written twice on purpose. Each callback is opaque to the compiler,
 * so it has to be re-established after the first one runs -- and the firmware
 * does exactly that rather than assuming the output stayed where it was put.
 */
void app_blinkStop(int channel)
{
	appBlinkChannel_t *c;
	void (*fn)(void);

	if(channel > OUTPUT_CHANNELS - 1){
		return;
	}
	c = &appBlinkChannels[channel];

	c->ticksLeft = 0;
	c->count = 0;

	fn = c->fns.offFn;
	c->state = 0;
	if(fn){
		fn();
	}

	fn = c->fns.doneFn;
	c->state = 0;
	if(fn){
		fn();
	}
}

/*
 * The 50 ms tick. Everything the pattern does happens here: counting down to
 * the next transition, flipping between the on and off halves, and consuming a
 * repeat each time it comes back round to on. A count of 255 means "keep
 * going" and is never decremented.
 *
 * Returning -1 once both channels are idle stops the timer, so an idle plug is
 * not waking up twenty times a second for nothing.
 */
s32 app_blinkTick(void *arg)
{
	int i;
	u16 ms;
	void (*fn)(void);

	for(i = 0; i < OUTPUT_CHANNELS; i++){
		appBlinkChannel_t *c = &appBlinkChannels[i];

		if(c->count == 0){
			continue;
		}
		if(c->ticksLeft != 0){
			c->ticksLeft--;
			continue;
		}

		/* A repeat is spent on the way back round to on. */
		if(c->phase == 0){
			if(c->count != BLINK_FOREVER){
				if(--c->count == 0){
					fn = c->fns.doneFn;
					c->state = 0;
					if(fn){
						fn();
					}
					continue;
				}
			}
		}

		/* Toggle once, then act on where that left it -- the firmware forms
		 * !phase in one place and branches on the result, rather than
		 * assigning a constant in each arm. */
		c->phase = !c->phase;
		if(c->phase){
			fn = c->fns.onFn;
			c->state = 1;
			if(fn){
				fn();
			}
			ms = c->onMs;
		}else{
			fn = c->fns.offFn;
			c->state = 0;
			if(fn){
				fn();
			}
			ms = c->offMs;
		}
		/* One division, shared by both arms -- the firmware jumps to a common
		 * tail for it rather than dividing in each. */
		c->ticksLeft = ms / BLINK_TICK_MS;
	}

	if(appBlinkChannels[0].count){
		return 0;
	}
	return appBlinkChannels[1].count ? 0 : -1;
}
