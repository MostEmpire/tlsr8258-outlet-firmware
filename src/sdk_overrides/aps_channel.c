/*
 * aps_channel.c -- the APS channel mask.
 *
 * 0xdea8, twenty-four bytes, and it is one assignment. The four bytes go out
 * one at a time because aps_ib is packed and its first member is therefore not
 * known to be aligned; the firmware stores byte 0 then shifts the value right
 * eight, sixteen and twenty-four for the rest.
 */

/*
 * Copyright (c) 2021, Telink Semiconductor (Shanghai) Co., Ltd. ("TELINK")
 *   (the Telink Zigbee SDK, whose functions this file replaces)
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
 * The parts taken from the Telink Zigbee SDK are also available under the
 * Apache License, Version 2.0 (external/SDK/LICENSE.txt).
 *
 * SPDX-License-Identifier: LGPL-3.0-or-later
 */
#include "fw.h"
#include "aps_ib.h"
#include "aps_channel.h"


/* Set the APS channel mask (aps_ib.aps_channel_mask), one bit per channel. */
void zb_apsChannelMaskSet(u32 mask)
{
	aps_ib.aps_channel_mask = mask;
}
