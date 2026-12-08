/*
 * app_time.c -- keeping the Time cluster's clock.
 *
 * One tick, one second. zclTime_local_time is attribute 0x0007 of cluster
 * 0x000A, and this is the only thing that advances it -- the plug has no real
 * time source of its own, so the value is however many seconds have passed
 * since whatever last set it.
 *
 * Returns 0, so the timer runs for as long as the plug does.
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
#include "app_time.h"
#include "app_attributes.h"
#include "app_timers.h"


/* The 1 s tick: advance the Time cluster's local time. Keeps running. */
s32 app_timeTickCb(void *arg)
{
	zclTime_local_time++;
	return 0;
}

/*
 * Arms the sync timer. Its callback re-arms itself by returning 300000, so this
 * only matters for the first shot and for anything that wants to resync sooner.
 */
void app_timeSyncTimerStart(u32 ms)
{
	swTimerStart(&appTimeSyncTimer, ms);
}
