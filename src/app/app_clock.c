/*
 * app_clock.c -- the millisecond clock the software timers run on.
 *
 * app_hwInit hands this to swTimerInit, so every software timer's notion of
 * time comes from here. The conversion itself is app_time.h's app_nowMs.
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
#include "sdk_drv_hw.h"
#include "sdk_register.h"


/* app_nowMs (app_time.h) as a function, for swTimerInit. */
u32 clock_ms(void)
{
	return app_nowMs();
}
