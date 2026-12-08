/*
 * sw_timer.h -- Tuya's software timer, which is not part of the Telink SDK.
 *
 * Ten functions at 0x1401c..0x14232, inside the 12 KB application block. The
 * struct is not inferred: swTimerStart at 0x1401c writes all three fields in
 * order, so the layout is read straight off it.
 *
 * The SDK has its own timers (ev_timer). This is a second, simpler mechanism
 * Tuya added: a fixed table of (timer, callback) pairs in .data, ticked from
 * the main loop against a clock the application registers.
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
#ifndef SW_TIMER_H
#define SW_TIMER_H

#include "fw.h"

typedef struct {
	u32 interval;   /* +0 the period, in the clock's units (milliseconds)   */
	u32 remain;     /* +4 counts down to zero, then the callback runs       */
	u8  running;    /* +8 zero while stopped, and while its callback runs   */
} swTimer_t;        /* 9 bytes: -fpack-struct, so nothing is padded         */

/*
 * A callback returns the delay it wants next:
 *
 *    > 0   use this as the new period, and keep running
 *    == 0  keep the period it already had, and keep running
 *    < 0   stay stopped
 *
 * and it is passed *its own timer* as the argument. That is what makes
 * swTimerInterval(arg) inside a callback mean "how long since I last ran":
 * the callback only runs when the period expires.
 */
typedef s32 (*swTimerCb_t)(void *timer);

typedef struct {
	swTimer_t   *timer;
	swTimerCb_t  cb;
} swTimerEntry_t;   /* 8 bytes */

/* 0x841f20, in the part of .data that is still carved. Null-terminated: the
 * loops stop at the first entry whose timer pointer is zero.
 *
 * The alignment is load-bearing. -fpack-struct makes the type's own alignment
 * 1, and swTimerTick reads the first entry with an aligned word load and every
 * later one byte by byte -- which it can only do knowing the table itself is
 * 4-aligned. Without this it reads the first one byte-wise too. */
extern swTimerEntry_t swTimerTab[] __attribute__((aligned(4)));

/* 0x842500. The application hands swTimerInit a clock; everything else is
 * expressed as differences against the last reading. */
typedef struct {
	u32 last;               /* +0 the previous reading                     */
	u32 (*clock)(void);     /* +4 registered by swTimerInit                */
} swTimerClock_t;

/* Aligned for the same reason swTimerTab is: the firmware reads and writes
 * both fields with aligned word instructions (`ldr r3, [r4, #4]' at 0x141f0),
 * which -fpack-struct only permits when the object's alignment is known. */
extern swTimerClock_t swTimerClock __attribute__((aligned(4)));

void swTimerStart(swTimer_t *t, u32 ms);      /* 0x1401c */
void swTimerStop(swTimer_t *t);               /* 0x14044 */
u32  swTimerInterval(void *t);                /* 0x1404c */
u8   swTimerIsRunning(swTimer_t *t);          /* 0x14064 */
void swTimerTick(u32 elapsed);                /* 0x14068 */

void swTimerRun(void);                        /* 0x140d0 */
void swTimerClearAll(void);                   /* 0x141a4 */
u32  swTimerElapsed(void);                    /* 0x141ec */
void swTimerInit(u32 (*clock)(void));         /* 0x14214 */
void swTimerTask(void);                       /* 0x1422c */

#endif /* SW_TIMER_H */
