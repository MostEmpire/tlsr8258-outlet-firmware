/*
 * app_rf.h -- the raw-radio receive hook (app_rf.c) and the commissioning probe
 * built on it (app_rf_probe.c, app_rf_probe_accept.c).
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
#ifndef APP_RF_H
#define APP_RF_H
#include "fw.h"
#include "rf_callbacks.h"  /* rf_rxDoneCb_t */

/* app_rf.c */
void app_rfSetRxHandler(rf_rxDoneCb_t cb);

/* app_rf_probe.c */
void app_rfProbeStart(void);
s32  app_rfProbeRxCb(u8 *pkt, u32 length, u32 timestamp, s8 rssi);
s32  app_rfProbeTimeoutCb(void);

/* app_rf_probe_accept.c */
void app_rfProbeAccepted(u8 arg);

#endif /* APP_RF_H */
