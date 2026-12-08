/*
 * app_button_input.c -- sampling the button and repeating while it is held.
 *
 * Two timers drive one descriptor. The sampling one shifts the debounced pin
 * state into a register and keeps running; the hold one ticks while the button
 * is down, calling whatever was registered for a repeat, and stops itself as
 * soon as the button comes up.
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
#include "app_timers.h"

#include "app_button.h"
#include "sdk_drv_hw.h"

/* BUTTON_SAMPLE_MS, HOLD_TICK_MS, LONG_PRESS_MS and EDGE_NONE are app_button.h's. */

s32 app_buttonSampleCb(void *arg)
{
	app_buttonSample();
	return 0;
}

/*
 * The hold repeat. It runs once a second while the button is down and stops
 * itself the moment the button comes up, which is what returning -1 means.
 *
 * The callback is handed the tick count. That is not a guess: the firmware
 * narrows the incremented byte and then keeps it in r0 across the store, the
 * load of the function pointer and the null test, which is only worth doing if
 * r0 is the argument. Adding the parameter was also what closed the last four
 * bytes of this function.
 *
 * 33 of 52 bytes still differ, and only in which arm falls through: the
 * firmware keeps the `state == 0' arm inline and puts the repeat out of line,
 * this build does the opposite. The mechanism is now known -- it is branch
 * probability, not code shape. GCC 4.5 predicts a block that returns a negative
 * constant as unlikely, so the -1 arm goes cold; the firmware has it hot.
 *
 * Ten source shapes give byte-for-byte the same output: both polarities of the
 * if, early return either way round, a result variable pre-initialised to -1, a
 * degenerate while, and `state < 1'. Seven increment spellings likewise.
 * `__builtin_expect(b->state == 0, 1)' does reproduce the firmware exactly,
 * which is how the mechanism was identified, but it is a diagnostic, not
 * something to leave in reconstructed source.
 *
 * -fno-guess-branch-probability also reproduces it exactly -- and is not the
 * answer: added to the vendor flags it breaks 18 files and 29 functions that
 * are currently byte-exact. Recorded so it is not proposed again.
 */
s32 app_buttonHoldTickCb(void *arg)
{
	appButton_t *b = &appButton[0];
	s32 ret;

	/*
	 * The hint is what reproduces this function. Everything else about it
	 * already agreed -- including the `lsl #24; lsr #24' on holdTicks, which
	 * the firmware has too -- and the only difference was which arm GCC kept
	 * inline. The firmware branches away when the button is held and falls
	 * through when it is not, so the idle case is the one to mark. Left
	 * alone, GCC picks the other way and everything after shifts.
	 */
	if(likely(b->state == 0)){
		b->holdTicks = 0;
		ret = -1;
	}else{
		b->holdTicks++;
		ret = 0;
		if(b->cb.onHoldTick){
			b->cb.onHoldTick(b->holdTicks);
		}
	}
	return ret;
}

/*
 * Install a button: its pin, the level that means "not pressed", and the six
 * callbacks, which arrive as one 24-byte block and are copied straight onto the
 * descriptor. Sampling starts here and never stops -- the 10 ms timer runs for
 * the life of the device, and it is the debounce shift register at +36 that
 * decides when a sample counts.
 *
 * edgeReported starts at 255 rather than at either level so that neither a
 * press nor a release is announced for the state the button happens to be in
 * at boot.
 *
 * idleLevel is an int, not a u8: the firmware moves the third argument into
 * place without narrowing it, and it is only ever truncated by the store.
 */
void app_buttonRegister(int idx, u32 pin, int idleLevel,
                        const appButtonCallbacks_t *cb)
{
	appButton_t *b = &appButton[idx];

	b->pin = pin;
	b->cb = *cb;
	b->pressStartMs = 0;
	b->idleLevel = idleLevel;
	b->holdTicks = 0;
	b->edgeReported = EDGE_NONE;
	b->state = 0;

	swTimerStart(&appButtonSampleTimer, BUTTON_SAMPLE_MS);
}
