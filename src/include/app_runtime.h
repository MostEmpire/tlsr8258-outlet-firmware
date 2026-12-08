/* Application-owned callback handles, endpoint and commissioning state. */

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
#ifndef APP_RUNTIME_H
#define APP_RUNTIME_H
#include "fw.h"
#include "app_attributes.h" /* shared Time/Tuya storage owns appSrcEndpoint */
#include "ev_timer_model.h" /* ev_timer_event_t */

/* Run on every transmission confirm, if anything has registered for it. */
extern void (*appDataCnfHook)(u8 status);
/* Told whenever the remaining identify time changes -- the new value on a write,
 * and zero when it runs out. Nothing in this build installs it, so the plug does
 * not visibly identify; the hook is there for a product that would. */
extern void (*appIdentifyHook)(u16 identifyTime);
extern s32 (*appNwkPendingAction)(void);
extern void *appDelayedActionTimer;
extern ev_timer_event_t *appIdentifyTimer;  /* app_identify.c's one-second tick */
extern u8 appNwkSteerAttempt;
extern u8 appRetryTimerSlot;
extern u8 appRfProbeSeen;
extern u8 appSrcEndpoint;
extern u8 appZclClusterNum;
extern u16 appFindBindClusters[1];

#endif
