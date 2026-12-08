/*
 * app_task.c -- the application's poll hook.
 *
 * user_init registers this with ev_on_poll, so it runs on every pass of the
 * stack's main loop.
 *
 * Reporting is the only conditional part: if nothing is configured to report
 * there is no point walking the table, and the periodic timer is stopped so it
 * is not woken for nothing. The software timers and the deferred attribute save
 * are polled either way.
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
#include "app_init.h"
#include "app_persistence.h"
#include "app_timers.h"
#include "zcl_reporting_tab.h"
#include "zcl_reporting.h"


/* The main-loop poll hook: check reporting, or stop its timer when nothing
 * reports, then run the software timers and the deferred save. */
void app_task(void)
{
	if(reportAttrActiveNumGet()){
		reportAttrChangeCheck();
	}else{
		zcl_reportingTimerStop();
	}

	app_swTimerPoll();
	appAttrsSavePoll();
}
