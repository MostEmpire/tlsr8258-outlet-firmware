/*
 * bdb_commissioning_start.c -- the two BDB entry points that select a
 * commissioning method and start it.
 *
 * These are Telink's, not Tuya's, and they are reconstructed from the SDK
 * source rather than inferred: zigbee/bdb/bdb.c has both functions and the
 * firmware matches them statement for statement.
 *
 * Two things pin the layout exactly, and neither is a guess. zb_info_t puts
 * bdbAttr at +144 (macPib 76, nwkNib 60, touchlinkAttr 8), and bdb_attr_t puts
 * commissioningMode at +10 (two u32 channel sets and a u16 group id). 144 + 10
 * is 154, which is the offset the firmware uses from the base of g_zbInfo.
 *
 * The four assignments compile to four separate read-modify-writes on that one
 * byte, which is the same bitfield signature that identified appState's
 * commissionFlags in round 78 -- `x |= 1; x |= 2;' would fold into a single
 * `|= 3', and four bitfield assignments do not.
 *
 * Redundant, and kept deliberately. Round 84 found that compiling the SDK's own
 * zigbee/bdb/bdb.c reproduces these functions byte for byte, so this file is a
 * transcription of code the toolchain can already build from Telink's source.
 * It stays only because bdb.c cannot be registered as a unit: its matching
 * functions call static siblings that still differ, and a placed object must
 * bring its whole static call graph. If those siblings are ever matched, the
 * right move is to register these three from bdb.c and delete this file.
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
#include "bdb_types.h"
#include "bdb_commissioning_start.h"
#include "bdb_commission.h"
extern zb_info_t g_zbInfo __attribute__((aligned(4)));	/* alignment view: this unit sees it 4-aligned */

/*
 * `u32', although the mirrored bdb.c declares it `u8'. Round 341 tried the
 * header's type on the grounds that both build byte-identically -- and they do,
 * because every caller passes a small constant, so nothing narrows at any call
 * site that is *placed*. `shape' then went from 29 to 30: a **parked** function
 * moved out of layout-only and into real differences under the narrower type.
 *
 * So the image does decide this, and it decides for u32; the mirror is a
 * different revision of the SDK here. The lesson is the general one -- a build
 * that cannot tell two spellings apart is not an image that cannot, because the
 * parked functions carry evidence the placed build never sees.
 */

/* Classic join: steer only. */
u8 bdb_networkSteerStart(void)
{
	g_bdbAttrs.commissioningMode.networkFormation = 0;
	g_bdbAttrs.commissioningMode.touchlink = 0;
	g_bdbAttrs.commissioningMode.findOrBind = 0;
	g_bdbAttrs.commissioningMode.networkSteer = 1;

	return bdb_topLevelCommissioning(BDB_COMMISSIONING_ROLE_TARGET);
}

/* Touchlink, which also leaves steering enabled. The role is the caller's. */
u8 bdb_networkTouchLinkStart(u8 role)
{
	g_bdbAttrs.commissioningMode.networkSteer = 1;
	g_bdbAttrs.commissioningMode.networkFormation = 0;
	g_bdbAttrs.commissioningMode.findOrBind = 0;
	g_bdbAttrs.commissioningMode.touchlink = 1;

	return bdb_topLevelCommissioning(role);
}
