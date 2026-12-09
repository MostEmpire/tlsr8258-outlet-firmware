/*
 * app_save.c -- raising and polling the request to persist the plug's state.
 *
 * Kept apart from app_meter.c deliberately. appAttrsSaveRequest is two
 * instructions, so GCC inlines it wherever it can see it, and the firmware does
 * not: app_energyAccumulate calls it and saves lr to do so. Separate translation
 * units is what reproduces that, and it is very likely how the original was
 * arranged -- the two functions sit 4.5 KB apart in the image.
 *
 * The flag lives at offset 2 of a small block of application state at 0x847904,
 * not as a variable of its own: the firmware loads the block's base and writes
 * [base, #2]. The +0 and +1 bytes are
 * unused by the four original functions that reference this state block.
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
#include "sdk_ev_timer.h"
#include "app_persistence.h"
#include "app_runtime.h"
#include "app_state.h"
#include "app_hal.h"           /* app_reboot */


/* Ask for a deferred save; appAttrsSavePoll (app_task) turns it into the
 * coalescing timer. */
void appAttrsSaveRequest(void)
{
	appState.savePending = 1;
}


/*
 * How long the plug must go without a new save request before it writes. A
 * write keeps interrupts off for each flash page program, and the occasional
 * NV sector changeover for a whole sector erase, during which the radio cannot
 * acknowledge frames. A controller switching several outlets, or retrying a
 * command, sends its frames within about a second of each other; 1.5 s puts
 * the write after such a burst instead of inside it.
 */
#define SAVE_COALESCE_MS  1500

extern void *appDelayedActionTimer __attribute__((aligned(4)));


/*
 * The exception handler: persist whatever changed, then reboot. Anything the
 * plug has learned since the last write would otherwise be lost, which is why
 * the save comes first.
 */
void appSysException(void)
{
	appAttrsSave();
	app_reboot();
}

/* Fires once, SAVE_COALESCE_MS after the last request. Returning -1 stops the timer; the
 * handle is cleared first so appAttrsSaveTimerStart knows it is free. */
s32 appAttrsSaveTimerCb(void *arg)
{
	appAttrsSave();
	appDelayedActionTimer = 0;
	return -1;
}

/* Restart if already running, so a burst of requests collapses into one write
 * SAVE_COALESCE_MS after the last of them rather than one per request. */
void appAttrsSaveTimerStart(void)
{
	if(appDelayedActionTimer){
		ev_on_timer(appDelayedActionTimer, SAVE_COALESCE_MS);
		return;
	}
	appDelayedActionTimer = ev_timer_taskPost(appAttrsSaveTimerCb, 0,
	                                          SAVE_COALESCE_MS);
}

/* Called from app_task on every pass. */
void appAttrsSavePoll(void)
{
	if(appState.savePending){
		appState.savePending = 0;
		appAttrsSaveTimerStart();
	}
}
