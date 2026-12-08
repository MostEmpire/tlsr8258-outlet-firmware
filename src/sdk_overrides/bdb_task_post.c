/*
 * bdb_task_post.c -- turning a delay into a BDB event.
 *
 * 0xd444, twenty bytes: sixteen of code and one pool word.
 *
 * The event layer has two ways to reach the BDB task. tl_zbTaskPost delivers
 * now; ev_timer_taskPost delivers after a delay but calls its callback directly
 * rather than posting anything. This is the join between them -- a timer
 * callback whose whole job is to forward its argument to bdb_task -- so a BDB
 * event can be scheduled for later and still arrive as an event rather than as
 * a call from timer context.
 *
 * Returning -1 is how this event layer cancels a repeat, so the timer fires
 * exactly once and then removes itself. Anything that wanted a repeating BDB
 * event would have to return something else, and nothing does.
 *
 * bdb_zdoStartDevCnf is the caller, scheduling the next commissioning step two
 * hundred milliseconds after a successful start.
 */

/*
 * Copyright (c) 2021, Telink Semiconductor (Shanghai) Co., Ltd. ("TELINK")
 *   (the Telink Zigbee SDK, whose functions this file replaces)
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
 * The parts taken from the Telink Zigbee SDK are also available under the
 * Apache License, Version 2.0 (external/SDK/LICENSE.txt).
 *
 * SPDX-License-Identifier: LGPL-3.0-or-later
 */
#include "fw.h"
#include "zb_task_queue.h"   /* tl_zbTaskPost */
#include "sdk_bdb.h"
#include "bdb_task_post.h"


/*
 * One-shot ev_timer callback: post bdb_task with arg to the task queue, then
 * return -1 so the timer is removed. bdb_zdoStartDevCnf schedules it.
 */
s32 bdb_taskPostTimerCb(void *arg)
{
	tl_zbTaskPost(bdb_task, arg);

	return -1;
}
