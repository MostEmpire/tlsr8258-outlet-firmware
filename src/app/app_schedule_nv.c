/*
 * app_schedule_nv.c -- persisting the plug's schedule settings.
 *
 * The settings live in one SRAM area starting at appScheduleCfg and are written
 * back as two NV items of module 3: the first 70 bytes as item 0xC1, the 66
 * after it as item 0xC2. The split is why there are two functions rather than
 * one, and the firmware loads the second block's address as a separate
 * literal.
 *
 * app_onOffTimerUpdate reads a u16 at +136, past both saved blocks, and starts
 * a timer for that many seconds, so the tail of the area is the countdown.
 * app_calendarUpdateCb writes into both blocks and calls both of these, and
 * app_alternatingTimerCb reads the first. The layout, appScheduleCfg_t, is
 * app_schedule.h's.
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
#include "app_persistence.h"
#include "app_schedule.h"
#include "sdk_drv_nv.h"

/*
 * The two items are the two halves of appScheduleCfg, written from the struct
 * itself rather than through separate externs.
 *
 * Item 0xC1 is schedule[10], 70 bytes at offset 0. Item 0xC2 is alternating[6],
 * 66 bytes at offset 70 -- which is what the address in the firmware's literal
 * pool resolves to. It had been carried as a symbol of its own called
 * `appCalendarCfg', and that name was wrong twice over: the block is the
 * alternating table, not a calendar, and it is not a separate object at all but
 * the middle of this one. The lengths are sizeof now, so they cannot drift from
 * the arrays they describe.
 */
void app_scheduleCfgSaveToNv(void)
{
	nv_flashWriteNew(1, NV_MODULE_ZCL, NV_ITEM_SCHEDULE,
	                 sizeof(appScheduleCfg.schedule),
	                 (u8 *)appScheduleCfg.schedule);
}

/* Write the alternating table (appScheduleCfg.alternating) to NV item
 * NV_ITEM_ALTERNATING. */
void app_calendarCfgSaveToNv(void)
{
	nv_flashWriteNew(1, NV_MODULE_ZCL, NV_ITEM_ALTERNATING,
	                 sizeof(appScheduleCfg.alternating),
	                 (u8 *)appScheduleCfg.alternating);
}
