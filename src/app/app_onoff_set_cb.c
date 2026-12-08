/*
 * app_onoff_set_cb.c -- the on/off action the schedule table is given.
 *
 * app_hwInit registers three of these with app_scheduleInit; this is the middle
 * one, and it does nothing but narrow its argument and pass it on. Its own
 * translation unit for the usual reason.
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
#include "app_onoff.h"


/* The schedule table's set action: switch the relay to cmd (0 off, 1 on). */
void app_onOffSetCb(u8 cmd)
{
	app_onOffSet(cmd);
}
