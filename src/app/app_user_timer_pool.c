/*
 * app_user_timer_pool.c -- the pool behind the 32 user timer trampolines.
 *
 * Each slot is 14 bytes and the callback pointer sits at offset 9, which is odd
 * -- so with -fpack-struct the compiler fetches it as a byte, a halfword and a
 * byte rather than a word, and that is exactly what the firmware does.
 *
 * A callback returning negative means it is finished. The slot is then released,
 * but only when the low two bits of its flag byte are 1: that marks a one-shot
 * registration, and a repeating one keeps its slot.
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
#include "app_user_timers.h"


/* Slots 0..15 are addressed by index; 16..31 are handed out on demand. */
#define USER_TIMER_DYNAMIC_FIRST  16

#define USER_TIMER_FREE      0
#define USER_TIMER_ONESHOT   1
#define USER_TIMER_REPEATING 3
#define USER_TIMER_NONE      255

/*
 * Run slot's callback; the trampolines in app_user_timers.c call it. Returns
 * the callback's result when it is not negative (the software timer's next
 * period). A negative result, or no callback, gives -1; after a negative
 * result a one-shot slot is released.
 */
s32 app_userTimerFire(int slot)
{
	appUserTimer_t *e = &appUserTimers[slot];
	s32 (*fn)(void) = e->fn;
	s32 r;

	if(fn == 0){
		return -1;
	}

	r = fn();
	if(r >= 0){
		return r;
	}

	if((e->flags & 3) == 1){
		e->flags = 0;
	}
	return -1;
}


/*
 * Claim a slot. The flag byte goes to 3, which app_userTimerFire reads as "not
 * one-shot" -- it only releases a slot whose low two bits are exactly 1.
 */
void app_userTimerStart(u8 slot, s32 (*fn)(void), u32 ms)
{
	appUserTimer_t *e;

	if(slot > USER_TIMER_SLOTS - 1){
		return;
	}
	e = &appUserTimers[slot];

	e->fn = fn;
	e->flags = USER_TIMER_REPEATING;
	swTimerStart(&e->timer, ms);
}

/* Stop slot's timer and release the slot. An index past the pool is ignored. */
void app_userTimerStop(u8 slot)
{
	appUserTimer_t *e;

	if(slot > USER_TIMER_SLOTS - 1){
		return;
	}
	e = &appUserTimers[slot];

	swTimerStop(&e->timer);
	e->fn = 0;
	e->flags = 0;
}

/*
 * Take any free slot from the dynamic half and let it release itself. Nothing
 * is returned, so the caller has no way to stop it early -- which is the point
 * of marking it one-shot.
 *
 * Public since round 545 for source linking. The canonical comparison still
 * selects the carved implementation; the functional image selects the compiled
 * body when its code and dependencies fit their original slots.
 *
 * BYTE-EXACT (round 585). The slot pointer is taken at the top of the loop
 * body, before the flag test, and the test reads through it. That is what gives
 * the image's loop head: GCC then keeps a zero-based word counter, a pointer
 * walking the flag bytes and the slot index as counter+16, and never narrows
 * the u8. Indexing the array in the test and taking the pointer only inside
 * the `if' made it keep the biased u8 as its counter and narrow it every pass;
 * rounds 200 and 280 measured counter types, zero-based loops, walking pointers
 * and pass switches against that shape without moving it.
 */
void app_userTimerAddOneShot(s32 (*fn)(void), u32 ms)
{
	u8 i;

	for(i = USER_TIMER_DYNAMIC_FIRST; i < USER_TIMER_SLOTS; i++){
		appUserTimer_t *e = &appUserTimers[i];

		if(e->flags == USER_TIMER_FREE){
			e->fn = fn;
			e->flags = USER_TIMER_ONESHOT;
			swTimerStart(&e->timer, ms);
			return;
		}
	}
}

/*
 * The same, but the slot persists and its index comes back so it can be
 * stopped later. 255 means the dynamic half is full.
 *
 * Here the firmware does narrow the counter -- lsl 24 / lsr 24, a logical
 * shift, so the variable is unsigned -- because it is also the return value.
 * That is the one place the two functions genuinely differ, and it is what
 * rules out them sharing an inlined allocator.
 *
 * BYTE-EXACT (round 585). As in app_userTimerAddOneShot the slot pointer is
 * taken before the flag test. The busy slot is skipped with `continue' rather
 * than the claim nested in an `if': nested, the full-pool return is laid out
 * inline and the claim jumps back to it, where the image falls through from
 * the claim into the one shared return.
 */
u8 app_userTimerAddRepeating(s32 (*fn)(void), u32 ms)
{
	u8 i;

	for(i = USER_TIMER_DYNAMIC_FIRST; i < USER_TIMER_SLOTS; i++){
		appUserTimer_t *e = &appUserTimers[i];

		if(e->flags != USER_TIMER_FREE){
			continue;
		}

		e->fn = fn;
		e->flags = USER_TIMER_REPEATING;
		swTimerStart(&e->timer, ms);
		return i;
	}
	return USER_TIMER_NONE;
}
