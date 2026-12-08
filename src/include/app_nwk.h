/*
 * app_nwk.h -- joining the network: app_nwk.c and app_nwk_retry.c.
 *
 * The BDB callbacks are in app_bdb.h and the network hooks in app_nwk_hooks.h.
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
#ifndef APP_NWK_H
#define APP_NWK_H
#include "fw.h"

/* How long a steering window lasts, from the button and from the RF probe. */
#define NWK_STEER_SECONDS       180

/* app_nwk_retry.c: the next attempt waits NWK_RETRY_BASE_MS plus a random 1
 * to NWK_RETRY_JITTER_MASK ms; once the steering window has run out the radio
 * is parked on NWK_PARK_CHANNEL instead. */
#define NWK_PARK_CHANNEL        26
#define NWK_RETRY_JITTER_MASK   15
#define NWK_RETRY_BASE_MS       50

/* app_nwk.c */
void app_nwkSteerStart(u32 seconds);
s32  app_nwkTouchLinkAction(void);

/* app_nwk_retry.c */
void app_nwkActionRetry(void);

#endif /* APP_NWK_H */
