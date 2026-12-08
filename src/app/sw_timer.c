/*
 * sw_timer.c -- Tuya's software timer. See sw_timer.h for the struct and the
 * callback contract.
 *
 * Ten functions, none of them from the Telink SDK. Every one is read off the
 * image rather than guessed: the struct comes from swTimerStart writing all
 * three fields at 0x1401c, the table walk from swTimerTick at 0x14068, and the
 * return-value protocol from swTimerRun at 0x14146..0x1419a, which tests the
 * callback's result against zero three ways.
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
#include "sw_timer.h"
#include "sdk_string.h"


/* Start t with period ms; a running timer is restarted. */
void swTimerStart(swTimer_t *t, u32 ms)
{
	t->running = 1;
	t->interval = ms;
	t->remain = ms;
}

void swTimerStop(swTimer_t *t)
{
	t->running = 0;
}

/* Takes void * because that is how callbacks reach it: swTimerRun passes each
 * one its own timer as an untyped argument. */
u32 swTimerInterval(void *t)
{
	return ((swTimer_t *)t)->interval;
}

u8 swTimerIsRunning(swTimer_t *t)
{
	return t->running;
}

/* Take elapsed off the remaining time of every running timer, clamped at 0. */
void swTimerTick(u32 elapsed)
{
	if(elapsed == 0){
		return;
	}

	for(swTimerEntry_t *e = swTimerTab; e->timer; e++){
		swTimer_t *t = e->timer;
		if(t->running){
			if(elapsed < t->remain){
				t->remain -= elapsed;
			}else{
				t->remain = 0;
			}
		}
	}
}

/*
 * One pass of the software timers, from the main loop (swTimerTask). Time
 * since the last pass is taken off every timer, and each running timer that
 * reached zero is stopped and its callback run with the timer as argument.
 * The return value then decides what happens next (see swTimerCb_t).
 */
void swTimerRun(void)
{
	swTimerTick(swTimerElapsed());

	for(swTimerEntry_t *e = swTimerTab; e->timer; e++){
		swTimer_t *t = e->timer;
		if(!t->running){
			continue;
		}
		if(t->remain){
			continue;
		}

		/* Cleared before the callback runs, so a callback that neither
		 * reschedules nor asks for a new period simply stays stopped. */
		t->running = 0;

		/* e->timer, not the local t: the firmware rebuilds the pointer from
		 * the table for the call (four byte loads at 0x14132) rather than
		 * reusing the copy it already has. */
		s32 next = e->cb(e->timer);
		if(next > 0){
			t->running = 1;
			t->interval = next;
			t->remain = next;
		}else if(next == 0){
			/* Written in three statements, and the order of all three matters.
			 * `interval' is read into a local first, because the firmware
			 * loads it at 0x14176 before touching the flag; and `running = 1'
			 * comes before the store to `remain', because GCC hoists the
			 * constants it needs in the loop -- 1 for the flag, 255 for the
			 * byte-splitting of a packed u32 -- in order of first use, and the
			 * firmware materialises 1 first (`movs r7,#1; movs r6,#255' at
			 * 0x140e2). Assigning t->remain = t->interval directly gets both
			 * facts wrong at once. */
			u32 iv = t->interval;
			t->running = 1;
			t->remain = iv;
		}
	}
}

/*
 * swTimerClearAll and swTimerElapsed are marked noinline because the firmware
 * *calls* them -- swTimerInit at 0x14218, swTimerRun at 0x140d2 -- where GCC
 * left to itself folds both into their single caller. The attribute states the
 * observed fact. What produced it in the original is not established: most
 * likely these functions live in a translation unit of their own, or are
 * called from somewhere else in the 12 KB application block that is still
 * carved. Worth revisiting once more of that block is named.
 */
__attribute__((noinline)) void swTimerClearAll(void)
{
	for(swTimerEntry_t *e = swTimerTab; e->timer; e++){
		/* memset, not three field assignments: the firmware clears the nine
		 * bytes through a walking pointer (`strb [r3,#0]; strb [r3,#1];
		 * adds r3,#2; ...' at 0x141ae), which is how GCC expands a memset of
		 * a packed object whose alignment it does not know. Field assignments
		 * come out as fixed offsets from one base. */
		memset(e->timer, 0, sizeof(swTimer_t));
	}
}

/*
 * Time since the previous call. The 3 on wrap is the firmware's own choice, not
 * a placeholder: when the clock goes backwards it reports three units rather
 * than a huge positive difference, which would expire every timer at once.
 */
__attribute__((noinline)) u32 swTimerElapsed(void)
{
	u32 now = swTimerClock.clock();

	if(now < swTimerClock.last){
		swTimerClock.last = now;
		return 3;
	}

	u32 elapsed = now - swTimerClock.last;
	swTimerClock.last = now;
	return elapsed;
}

/* Clear every timer in swTimerTab and set the clock they run on; app_hwInit
 * passes clock_ms. */
void swTimerInit(u32 (*clock)(void))
{
	swTimerClearAll();
	swTimerClock.clock = clock;
	swTimerClock.last = 0;
}

/* Registered with the scheduler; it exists only to give swTimerRun a symbol
 * the task table can hold.
 */
void swTimerTask(void)
{
	swTimerRun();
}
