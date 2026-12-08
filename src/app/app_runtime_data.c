/* Boot values and zero-initialized state, formerly supplied only by SRAM carving.
 * The endpoint starts at zero and is assigned during Tuya cluster registration. */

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
#include "app_runtime.h"
#include "app_ota.h"

void (*appDataCnfHook)(u8 status);
void (*appIdentifyHook)(u16 identifyTime);
s32 (*appNwkPendingAction)(void);
void *appDelayedActionTimer __attribute__((aligned(4)));
ev_timer_event_t *appIdentifyTimer;
u8 appNwkSteerAttempt;
u8 appRfProbeSeen;

u8 appRetryTimerSlot = 255;
u8 appZclClusterNum = 9;
u16 appFindBindClusters[1] = {0x0006}; /* On/Off */

appOtaPreamble_t appOtaPreamble __attribute__((aligned(4))) = {
	.fileVer = 0x10003607,
	.totalImageSize = 0,
	.imageType = 0x020c,
	.manufacturerCode = 0x1141,
};
appOtaCallbacks_t appOtaCb __attribute__((aligned(4))) = {
	.processMsgCbFunc = app_otaProcessMsgCb,
};
