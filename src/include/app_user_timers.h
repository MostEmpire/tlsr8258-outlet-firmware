/* The 32 packed user slots begin with the timer used by swTimerTab. */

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
#ifndef APP_USER_TIMERS_H
#define APP_USER_TIMERS_H
#include "sw_timer.h"

#define USER_TIMER_SLOTS 32
/* A slot variable that holds no timer, e.g. appRetryTimerSlot when idle. */
#define APP_TIMER_SLOT_NONE 255
typedef struct {
	swTimer_t timer;       /* +0: interval, remaining milliseconds, running */
	s32 (*fn)(void);       /* +9: user callback, intentionally unaligned */
	u8 flags;             /* +13: 0 free, 1 one-shot, 3 repeating */
} __attribute__((aligned(2))) appUserTimer_t;
/* Two-byte type alignment preserves the byte/halfword/byte pointer accesses.
 * The array base is independently four-aligned; each element remains 14 bytes. */
extern appUserTimer_t appUserTimers[USER_TIMER_SLOTS] __attribute__((aligned(4)));

/* app_user_timer_pool.c */
/* Arm slot `slot' with callback fn, period ms. */
void app_userTimerStart(u8 slot, s32 (*fn)(void), u32 ms);
/* Take a free slot for a one-shot timer; no slot is reported if none is free. */
void app_userTimerAddOneShot(s32 (*fn)(void), u32 ms);
/* Take a free slot for a repeating timer and return its index. */
u8   app_userTimerAddRepeating(s32 (*fn)(void), u32 ms);
s32  app_userTimerFire(int slot);
void app_userTimerStop(u8 slot);

/* app_user_timers.c: the swTimerTab callback of each slot, which hands its
 * own index to app_userTimerFire. */
s32 app_userTimerCb00(void *arg);
s32 app_userTimerCb01(void *arg);
s32 app_userTimerCb02(void *arg);
s32 app_userTimerCb03(void *arg);
s32 app_userTimerCb04(void *arg);
s32 app_userTimerCb05(void *arg);
s32 app_userTimerCb06(void *arg);
s32 app_userTimerCb07(void *arg);
s32 app_userTimerCb08(void *arg);
s32 app_userTimerCb09(void *arg);
s32 app_userTimerCb10(void *arg);
s32 app_userTimerCb11(void *arg);
s32 app_userTimerCb12(void *arg);
s32 app_userTimerCb13(void *arg);
s32 app_userTimerCb14(void *arg);
s32 app_userTimerCb15(void *arg);
s32 app_userTimerCb16(void *arg);
s32 app_userTimerCb17(void *arg);
s32 app_userTimerCb18(void *arg);
s32 app_userTimerCb19(void *arg);
s32 app_userTimerCb20(void *arg);
s32 app_userTimerCb21(void *arg);
s32 app_userTimerCb22(void *arg);
s32 app_userTimerCb23(void *arg);
s32 app_userTimerCb24(void *arg);
s32 app_userTimerCb25(void *arg);
s32 app_userTimerCb26(void *arg);
s32 app_userTimerCb27(void *arg);
s32 app_userTimerCb28(void *arg);
s32 app_userTimerCb29(void *arg);
s32 app_userTimerCb30(void *arg);
s32 app_userTimerCb31(void *arg);

#endif
