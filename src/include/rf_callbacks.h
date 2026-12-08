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

#ifndef RF_CALLBACKS_H
#define RF_CALLBACKS_H
#include "fw.h"

/* Both hooks may veto a frame by returning zero. The original call sites
 * compare the whole return register; the installed probe returns 0 or -1.
 * RX length is passed as a zero-extended byte in a word-wide argument, matching
 * the probe's interface. TX receives the payload pointer and its length. */
typedef s32 (*rf_rxDoneCb_t)(u8 *payload, u32 length, u32 timestamp, s8 rssi);
typedef s32 (*rf_txDoneCb_t)(u8 *payload, u8 length);
extern rf_rxDoneCb_t rf_rxDoneCb;
extern rf_txDoneCb_t rf_txDoneCb;
void rf_setRxDoneCb(rf_rxDoneCb_t callback);
void rf_setTxDoneCb(rf_txDoneCb_t callback);
#endif
