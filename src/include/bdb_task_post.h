/*
 * bdb_task_post.h -- prototypes for the non-static functions defined in
 * lib/bdb_task_post.c.
 *
 * Round 581: every non-static function gets exactly one prototype, here,
 * and every unit that calls one includes this rather than declaring it.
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
#ifndef BDB_TASK_POST_H
#define BDB_TASK_POST_H

#include "fw.h"

s32 bdb_taskPostTimerCb(void *arg);

#endif /* BDB_TASK_POST_H */
