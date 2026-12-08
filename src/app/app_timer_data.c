/* Reconstructed timer storage and all 44 original dispatch records.
 * Timer objects and user slots start zeroed. The table preserves original order:
 * callbacks can affect later entries within the same swTimerRun traversal.
 * appCountdownTimer exists but is absent from the original dispatch table.
 * These are source-link definitions; canonical comparison still uses carved data.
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
#include "app_timers.h"
#include "app_button.h"
#include "app_meter.h"
#include "app_output.h"
#include "app_schedule.h"
#include "app_time.h"
#include "zcl_reporting_tab.h"
#include "app_user_timers.h"
#include "rf_cca.h"

swTimer_t appButtonSampleTimer __attribute__((aligned(4)));
swTimer_t appButtonHoldTimer __attribute__((aligned(4)));
swTimer_t appButtonClickTimer __attribute__((aligned(4)));
swTimer_t appBlinkTimer __attribute__((aligned(4)));
swTimer_t appMeterTimer __attribute__((aligned(4)));
swTimer_t appTimeTimer __attribute__((aligned(4)));
swTimer_t appTimeSyncTimer __attribute__((aligned(4)));
swTimer_t appCalendarTimer __attribute__((aligned(4)));
swTimer_t appCountdownTimer __attribute__((aligned(4)));
swTimer_t appAlternatingSwTimer __attribute__((aligned(4)));
swTimer_t rfInitTimer __attribute__((aligned(4)));
swTimer_t zclReportingTimer __attribute__((aligned(4)));
swTimerClock_t swTimerClock __attribute__((aligned(4)));
appUserTimer_t appUserTimers[USER_TIMER_SLOTS] __attribute__((aligned(4)));

swTimerEntry_t swTimerTab[] __attribute__((aligned(4))) = {
	{&appUserTimers[0].timer, app_userTimerCb00},
	{&appUserTimers[1].timer, app_userTimerCb01},
	{&appUserTimers[2].timer, app_userTimerCb02},
	{&appUserTimers[3].timer, app_userTimerCb03},
	{&appUserTimers[4].timer, app_userTimerCb04},
	{&appUserTimers[5].timer, app_userTimerCb05},
	{&appUserTimers[6].timer, app_userTimerCb06},
	{&appUserTimers[7].timer, app_userTimerCb07},
	{&appUserTimers[8].timer, app_userTimerCb08},
	{&appUserTimers[9].timer, app_userTimerCb09},
	{&appUserTimers[10].timer, app_userTimerCb10},
	{&appUserTimers[11].timer, app_userTimerCb11},
	{&appUserTimers[12].timer, app_userTimerCb12},
	{&appUserTimers[13].timer, app_userTimerCb13},
	{&appUserTimers[14].timer, app_userTimerCb14},
	{&appUserTimers[15].timer, app_userTimerCb15},
	{&appUserTimers[16].timer, app_userTimerCb16},
	{&appUserTimers[17].timer, app_userTimerCb17},
	{&appUserTimers[18].timer, app_userTimerCb18},
	{&appUserTimers[19].timer, app_userTimerCb19},
	{&appUserTimers[20].timer, app_userTimerCb20},
	{&appUserTimers[21].timer, app_userTimerCb21},
	{&appUserTimers[22].timer, app_userTimerCb22},
	{&appUserTimers[23].timer, app_userTimerCb23},
	{&appUserTimers[24].timer, app_userTimerCb24},
	{&appUserTimers[25].timer, app_userTimerCb25},
	{&appUserTimers[26].timer, app_userTimerCb26},
	{&appUserTimers[27].timer, app_userTimerCb27},
	{&appUserTimers[28].timer, app_userTimerCb28},
	{&appUserTimers[29].timer, app_userTimerCb29},
	{&appUserTimers[30].timer, app_userTimerCb30},
	{&appUserTimers[31].timer, app_userTimerCb31},
	{&rfInitTimer, rfInitTimerCb},
	{&zclReportingTimer, reportAttrTimerCb},
	{&appButtonSampleTimer, app_buttonSampleCb},
	{&appButtonHoldTimer, app_buttonHoldTickCb},
	{&appBlinkTimer, app_blinkTick},
	{&appMeterTimer, app_meterCompute},
	{&appButtonClickTimer, app_buttonClickTimeoutCb},
	{&appTimeTimer, app_timeTickCb},
	{&appTimeSyncTimer, app_timeSyncRequestCb},
	{&appCalendarTimer, app_calendarUpdateCb},
	{&appAlternatingSwTimer, app_alternatingTimerCb},
	{0, 0},
};
