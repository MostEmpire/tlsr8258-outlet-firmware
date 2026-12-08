/* Complete Tuya timer storage shared by the application and dispatch table. */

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
#ifndef APP_TIMERS_H
#define APP_TIMERS_H
#include "sw_timer.h"

extern swTimer_t appButtonSampleTimer __attribute__((aligned(4)));
extern swTimer_t appButtonHoldTimer __attribute__((aligned(4)));
extern swTimer_t appButtonClickTimer __attribute__((aligned(4)));
extern swTimer_t appBlinkTimer __attribute__((aligned(4)));
extern swTimer_t appMeterTimer __attribute__((aligned(4)));
extern swTimer_t appTimeTimer __attribute__((aligned(4)));
extern swTimer_t appTimeSyncTimer __attribute__((aligned(4)));
extern swTimer_t appCalendarTimer __attribute__((aligned(4)));
extern swTimer_t appCountdownTimer __attribute__((aligned(4)));
extern swTimer_t appAlternatingSwTimer __attribute__((aligned(4)));
extern swTimer_t rfInitTimer __attribute__((aligned(4)));
extern swTimer_t zclReportingTimer __attribute__((aligned(4)));

/* app_oem_strings.c: the main loop's software-timer poll. */
void app_swTimerPoll(void);

#endif
