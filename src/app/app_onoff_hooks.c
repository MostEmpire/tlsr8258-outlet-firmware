/*
 * app_onoff_hooks.c -- small entry points onto the On/Off path.
 *
 * Deliberately not in app_onoff.c. Every one of these is a single call to
 * app_onOffSet or app_onOffTimerUpdate, and GCC inlines a function that small
 * whenever it can see the body -- the firmware does not, it calls them. A
 * separate translation unit is what reproduces that, the same reason
 * appAttrsSaveRequest is kept out of app_meter.c.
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
#include "app_schedule.h"
#include "app_attributes.h"

extern appOnOffAttrs_t appOnOffAttrs __attribute__((aligned(4)));


/* Unconditional off, used where there is no command to forward. */
void app_onOffTurnOff(void)
{
	app_onOffSet(0);
}

/* Forwards a command byte through the narrowing the ABI does not do for it. */
void app_onOffApply(u8 cmd)
{
	app_onOffSet(cmd);
}

/* Re-arms the timer from whatever the current state is, without changing it. */
void app_onOffTimerRefresh(void)
{
	app_onOffTimerUpdate(appOnOffAttrs.onOff);
}

/* Clear manufacturer attribute 0x8000 (childLock); the four-click gesture. */
void app_onOffMfgAttr8000Clear(void)
{
	appOnOffAttrs.childLock = 0;
}
