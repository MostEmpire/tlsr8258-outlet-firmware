/*
 * app_rf.c -- pointing the raw radio at a receive handler.
 *
 * Tuya listens for its own packets outside the Zigbee stack, and this is the
 * whole of the plumbing: install the callback the RX interrupt will run, and
 * put the transceiver in receive. Passing zero takes the handler away again,
 * which is how the two users of it stop listening.
 *
 * Its own translation unit -- the body is two calls, and every caller is
 * elsewhere.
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
#include "app_rf.h"
#include "rf_callbacks.h"
#include "rf_phy_api.h"
#include "sdk_mac_phy.h"

/* Install cb as the raw radio's receive hook (0 removes it) and put the
 * transceiver in receive. */
void app_rfSetRxHandler(rf_rxDoneCb_t cb)
{
	rf_setRxDoneCb(cb);
	rf_setTrxState(RF_STATE_RX);
}
