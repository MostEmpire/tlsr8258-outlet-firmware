/*
 * app_user_timers.c -- the 32 trampolines behind the user timer pool.
 *
 * swTimerTab's first 32 entries are one of these each. Every one does the same
 * thing -- hand its slot index to app_userTimerFire -- and they exist only
 * because the software timer API passes no context to a callback, so the index
 * has to be baked into the function.
 *
 * Their own translation unit: each is a single call, and GCC would inline
 * app_userTimerFire into all 32 if it could see the body.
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
#include "app_user_timers.h"


s32 app_userTimerCb00(void *arg) { return app_userTimerFire(0); }
s32 app_userTimerCb01(void *arg) { return app_userTimerFire(1); }
s32 app_userTimerCb02(void *arg) { return app_userTimerFire(2); }
s32 app_userTimerCb03(void *arg) { return app_userTimerFire(3); }
s32 app_userTimerCb04(void *arg) { return app_userTimerFire(4); }
s32 app_userTimerCb05(void *arg) { return app_userTimerFire(5); }
s32 app_userTimerCb06(void *arg) { return app_userTimerFire(6); }
s32 app_userTimerCb07(void *arg) { return app_userTimerFire(7); }
s32 app_userTimerCb08(void *arg) { return app_userTimerFire(8); }
s32 app_userTimerCb09(void *arg) { return app_userTimerFire(9); }
s32 app_userTimerCb10(void *arg) { return app_userTimerFire(10); }
s32 app_userTimerCb11(void *arg) { return app_userTimerFire(11); }
s32 app_userTimerCb12(void *arg) { return app_userTimerFire(12); }
s32 app_userTimerCb13(void *arg) { return app_userTimerFire(13); }
s32 app_userTimerCb14(void *arg) { return app_userTimerFire(14); }
s32 app_userTimerCb15(void *arg) { return app_userTimerFire(15); }
s32 app_userTimerCb16(void *arg) { return app_userTimerFire(16); }
s32 app_userTimerCb17(void *arg) { return app_userTimerFire(17); }
s32 app_userTimerCb18(void *arg) { return app_userTimerFire(18); }
s32 app_userTimerCb19(void *arg) { return app_userTimerFire(19); }
s32 app_userTimerCb20(void *arg) { return app_userTimerFire(20); }
s32 app_userTimerCb21(void *arg) { return app_userTimerFire(21); }
s32 app_userTimerCb22(void *arg) { return app_userTimerFire(22); }
s32 app_userTimerCb23(void *arg) { return app_userTimerFire(23); }
s32 app_userTimerCb24(void *arg) { return app_userTimerFire(24); }
s32 app_userTimerCb25(void *arg) { return app_userTimerFire(25); }
s32 app_userTimerCb26(void *arg) { return app_userTimerFire(26); }
s32 app_userTimerCb27(void *arg) { return app_userTimerFire(27); }
s32 app_userTimerCb28(void *arg) { return app_userTimerFire(28); }
s32 app_userTimerCb29(void *arg) { return app_userTimerFire(29); }
s32 app_userTimerCb30(void *arg) { return app_userTimerFire(30); }
s32 app_userTimerCb31(void *arg) { return app_userTimerFire(31); }
