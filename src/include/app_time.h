/*
 * app_time.h -- the local clock and the Time-cluster synchronisation:
 * app_clock.c, app_time.c, app_time_sync.c and app_time_util.c.
 *
 * The calendar (app_calendar.c) is declared in app_schedule.h with the rest of
 * the schedule machinery.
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
#ifndef APP_TIME_H
#define APP_TIME_H
#include "fw.h"
#include "sdk_drv_hw.h"         /* sysTimerPerUs */
#include "sdk_register.h"       /* reg_system_tick */

/*
 * Milliseconds from the free-running system tick. sysTimerPerUs is ticks per
 * microsecond, so the divisor is a thousand of those; it is decided at run
 * time, so the division is a real call. clock_ms is this as a function, and
 * the button sampler (app_button_press.c) expands it in place.
 */
static inline __attribute__((always_inline)) u32 app_nowMs(void)
{
	return reg_system_tick / (sysTimerPerUs * 1000);
}

/* app_clock.c: the millisecond clock app_hwInit hands to swTimerInit. */
u32  clock_ms(void);

/* app_time.c */
s32  app_timeTickCb(void *arg);               /* swTimerTab callback */
void app_timeSyncTimerStart(u32 ms);

/* app_time_sync.c */
s32  app_timeSyncRequestCb(void *arg);        /* swTimerTab callback */

/*
 * app_time_util.c. This is the definition's signature. app_calendar.c, its
 * only caller, deliberately does not include this header: it declares the
 * function u8(u16, u8, u8) itself, because the original unit did and the image
 * carries the narrowed arguments (round 166; tools/protos.py, verify.py
 * EXPECTED_PROTOS).
 */
int  app_dayOfWeek(int year, int month, int day);

#endif /* APP_TIME_H */
