/*
 * rf_phy.h -- the radio facts the RF driver (lib/mac_phy.c) works with.
 *
 * These were written twice, once in rf_irq.c and once in rf_pa.c, before it
 * became clear the two files are describing the same hardware; since round
 * 588 both are lib/mac_phy.c, the one unit the vendor compiled them in. They
 * belong to the SDK's zigbee/mac/includes/mac_phy.h; the offsets are the
 * firmware's.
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
#ifndef RF_PHY_H
#define RF_PHY_H

#include "fw.h"
#include "zb_info.h"
#include "timer_drv.h"
#include "rf_phy_api.h"
#include "sdk_mac_phy.h"

/*
 * The transceiver states (RF_STATE_TX, _RX and _OFF are sdk_mac_phy.h's). TX
 * and RX are the two working states; AUTO is the SDK's "receive, but turn
 * round to transmit unaided" mode, which the driver programs as plain
 * receive. OFF is everything else, including any value that is not a state at
 * all.
 */
#define RF_STATE_AUTO      2

/*
 * The value cached in rfMode. It takes the same numbering as the state, but it
 * records what the radio was actually put into rather than what was asked for,
 * so a request for AUTO leaves RF_MODE_RX behind.
 */
#define RF_MODE_TX         0
#define RF_MODE_RX         1
#define RF_MODE_OFF        3

/* 802.15.4 channel to MHz above 2400: 2405 + 5 * (ch - 11) - 2400. */
#define RF_CHAN_TO_FREQ_OFFSET(ch)   ((5 * (ch)) - 50)

/*
 * The RF driver reads one byte of this object, the current channel, and until
 * round 463 said so by declaring a type of its own that held the MAC PIB and
 * nothing after it. The model is in src/zb_info.h and is the whole of it; a
 * view that stops early is a second model however little it claims. zb_info.h
 * declares it plain; mac_phy.c redeclares it aligned(4), the view this header
 * used to give rf_irq.c and rf_pa.c.
 */
extern u8 rfMode;

/*
 * The external power amplifier's enable lines. Whether a board has a PA is a
 * run-time fact: fPaEn is set when the pins are configured, and every function
 * that touches the PA tests it first. The pins are u32 rather than u16 because
 * the firmware loads them with a word load.
 */
extern u8  fPaEn __attribute__((aligned(4)));
extern u32 rf_pa_txen_pin __attribute__((aligned(4)));
extern u32 rf_pa_rxen_pin __attribute__((aligned(4)));

void rf_trx_state_set(u8 state, s8 freqOffset);
void rf_paShutDown(void);

#endif
