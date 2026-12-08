/*
 * app_button_press.c -- the two halves of the button sampler that do not
 * reproduce yet.
 *
 * Both belong with the rest of the button code in app_button_input.c -- the
 * firmware has all of it adjacent, and the thunk they share sits between them
 * -- and should move back once they match. They are kept together here because
 * app_buttonSample calls app_buttonPressTick, so parking them in one file lets
 * that call stay local while the carved bytes remain what is linked.
 *
 * That sentence applies to app_buttonPressTick, and only to it: block ordering
 * alone, every instruction matching, the size matching, the head identical up
 * to the point where the held time is compared. The firmware puts the whole
 * five-second test out of line and keeps the `state == 2' test as the
 * fall-through; this build does the reverse.
 *
 * app_buttonSample below was a different case: the firmware carries its
 * released half twice. Since round 587 it is byte-exact -- the released half
 * is a helper inlined into both arms of the level test; see the note above
 * it. (The file name and the paragraph above predate that.)
 *
 * Tried, all producing byte-for-byte the same 141-byte difference: the nested
 * ifs written as one `&&', as `else if', with an explicit goto, with the state
 * loaded into a local first, with the early return turned into if/else, and
 * with the two arms inverted (147, worse). The two probability flags do not
 * explain it either -- -fno-guess-branch-probability makes it *worse* (221) and
 * -fno-reorder-blocks lands at 183 -- so unlike app_buttonHoldTickCb this is not
 * the negative-return heuristic. Round 585 added the state tests on the
 * outside (`if state == 1 ... else if state == 2', 215 differing), a switch on
 * the state (210) and the state == 2 arm first (166).
 *
 * Round 586: unlikely() on the `state == 2' test is the image's layout -- the
 * five-second test out of line, `state == 2' on the fall-through -- and takes
 * app_buttonPressTick from 141 bytes differing to 17. What is left is
 * register choice: sysTimerPerUs and the state trade r5 and r7, the
 * threshold compare comes out with its operands the other way round
 * (`tcmp r3, r0; tjcc' in the image), and the onHoldThreshold pointer is
 * assembled in r2/r3 swapped. Tried without effect: the threshold written
 * `LONG_PRESS_MS < heldMs', heldMs as u32, the state in a local, three
 * declaration orders of now/start/heldMs, unlikely() also on `state == 1';
 * worse: likely()/unlikely() on the threshold test (102-123), likely() on
 * `state == 1' (32).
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
#include "sdk_register.h"
#include "app_time.h"         /* app_nowMs */

/* BUTTON_SAMPLE_MS, HOLD_TICK_MS, LONG_PRESS_MS and EDGE_NONE are app_button.h's. */

/* The GPIO input registers (reg_gpio_in, eight bytes apart per group -- the
 * same layout as the output registers in drv_gpio.c, one group lower) are
 * sdk_register.h's. app_nowMs, the millisecond clock, is app_time.h's. */

/*
 * One debounced sample with the button down.
 *
 * The descriptor is reached through a pointer here rather than as appButton[0],
 * which is why every wide field is taken apart into bytes: a parameter carries
 * no alignment, and under -fpack-struct that means byte access. The two other
 * functions in this file go through the array and get word accesses.
 * Remaining difference is compiler-only (round 590): register-only: the same
 * calls, data accesses, constants and decisions; only registers, scheduling or
 * block order differ.
 */
static __attribute__((used)) void app_buttonPressTick(appButton_t *b)
{
	/* Read at the top, and it has to be: the tick register is volatile, so
	 * GCC cannot hoist the read here itself. Only the division sinks into
	 * the branch that uses it. */
	u32 now = app_nowMs();
	u32 start = b->pressStartMs;
	u16 heldMs;

	/* The press edge: announce it once, and start the repeat that will keep
	 * ticking for as long as the button stays down. */
	if(b->edgeReported != 0){
		b->edgeReported = 0;
		swTimerStart(&appButtonHoldTimer, HOLD_TICK_MS);
		if(b->cb.onPress){
			b->cb.onPress();
		}
	}

	if(b->state == 0){
		b->state = 1;
		b->pressStartMs = app_nowMs();
		return;
	}

	heldMs = (u16)(now - start);

	/* Crossing five seconds only moves the state on; the callback fires on
	 * the sample after that, which is why these are two separate tests
	 * rather than one.
	 *
	 * Round 282: the pair is not the lever. Joining the two into one `&&',
	 * putting the state test on the outside, and splitting the second into an
	 * early return all leave the function at exactly 141 bytes differing of
	 * 240 -- the first two spellings bit for bit identical to this one. The
	 * difference is the order the two state blocks are laid out in, not their
	 * content: the firmware reaches the state == 2 block with a single
	 * unsigned `tjcc' where this build tests `tjls' and then `state == 1', and
	 * both programs contain the same 115 instructions. */
	if(heldMs > LONG_PRESS_MS){
		if(b->state == 1){
			b->state = 2;
			return;
		}
	}
	if(unlikely(b->state == 2)){	/* unlikely(): the image's block order */
		if(b->cb.onHoldThreshold){
			b->cb.onHoldThreshold();
		}
		b->state = 3;
	}
}

/*
 * One tick of the 10 ms sampler.
 *
 * The pin level is shifted into the byte at +36 and nothing happens until that
 * byte reads all-ones or all-zeros -- eight samples in a row agreeing. The test
 * for that is written as the two values it excludes; GCC turns the pair of
 * inequalities into the single unsigned range check the firmware uses.
 *
 * Once a level is trusted, "not the idle level" is the held case and goes to
 * app_buttonPressTick. Everything below is the released case: it announces the
 * release edge once, reports how long the press lasted to whichever of the two
 * duration callbacks applies, and puts the descriptor back to idle.
 *
 * BYTE-EXACT (round 587). The firmware carries the released half twice, once
 * for each sampled level, and that is what the source does: the released case
 * is a static helper, called from both arms of a test on the sampled level,
 * and GCC inlines it at each call -- specialising the level-1 copy, which
 * reuses the sampled 1 as the constant it stores into edgeReported. Each arm
 * then asks the idle level the one question that applies to it (`!= 0' when
 * the pin reads 1, `== 0' when it reads 0), with the released call first and
 * the press tick in the else. Three more spellings were needed: the pin read
 * as the SDK's gpio_read() writes it, `reg & (pin & 0xff)' (gpio.h:225); the
 * long press hinted unlikely(), which it is, and which lays the long-press
 * callback out of line in both copies as the image does; and the helper not
 * written `inline' (no difference, so the plain form).
 *
 * Earlier rounds kept one copy -- `level != (idleLevel != 0)' -- at 180 bytes
 * of 268. Measured this round on the way: the helper with early returns from
 * the press arms (30), the arms written press-first (17), the level tested
 * `!= 1' first (17), likely/unlikely on the idle tests (24/171), likely() on
 * the long press (6); the plain `reg & pin' (30).
 */
static void app_buttonReleased(appButton_t *b)
{
	u16 heldMs;

	if(b->state == 0){
		return;
	}

	heldMs = (u16)(app_nowMs() - b->pressStartMs);

	if(b->edgeReported != 1){
		b->edgeReported = 1;
		if(b->cb.onRelease){
			b->cb.onRelease();
		}
	}

	if(unlikely(heldMs > LONG_PRESS_MS)){
		if(b->cb.onLongPress){
			b->cb.onLongPress(heldMs);
		}
	}else{
		if(b->cb.onShortPress){
			b->cb.onShortPress(heldMs);
		}
	}

	b->state = 0;
}

/*
 * One tick of the 10 ms sampler (app_buttonSampleCb). The pin level is shifted
 * into the debounce byte, and nothing happens until eight samples agree. A
 * trusted level that is not the idle level is the held case
 * (app_buttonPressTick); the idle level is the released case
 * (app_buttonReleased, expanded in both arms). Only button 0 is sampled.
 */
void app_buttonSample(void)
{
	appButton_t *b = &appButton[0];
	u16 pin = (u16)b->pin;
	u8 level;

	level = (reg_gpio_in(pin) & (pin & 0xff)) != 0;
	b->debounce = (u8)((b->debounce << 1) | level);

	if(b->debounce != 0x00 && b->debounce != 0xff){
		return;
	}

	if(level == 1){
		if(b->idleLevel != 0){
			app_buttonReleased(b);
		}else{
			app_buttonPressTick(b);
		}
	}else{
		if(b->idleLevel == 0){
			app_buttonReleased(b);
		}else{
			app_buttonPressTick(b);
		}
	}
}

