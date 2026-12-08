/*
 * bdb_types.h -- the BDB structures, as this image lays them out.
 *
 * These come from the Zigbee SDK headers, and every offset used here has been
 * checked against an instruction in the firmware rather than trusted:
 *
 *   g_zbInfo   bdbAttr at +144   (macPib 76 + nwkNib 60 + touchlinkAttr 8)
 *              commissioningMode  at +154, written by bdb_networkSteerStart
 *              commissioningStatus at +155, read by bdb_topLevelCommissioning
 *
 *   g_bdbCtx   clusterList at +20 and clusterNum at +36, written by
 *              bdb_findBindMatchClusterSet
 *              state at +39 and role at +41, read and written by
 *              bdb_topLevelCommissioning
 *
 * Six independent offsets agreeing with the SDK's field order is what says the
 * layout is right, not any one of them on its own.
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
#ifndef BDB_TYPES_H
#define BDB_TYPES_H

#include "fw.h"
#include "zb_info.h"

/* zigbee/bdb/includes/bdb.h -- commissioning role */
#define BDB_COMMISSIONING_ROLE_TARGET      2

/* commissioning status */
#define BDB_COMMISSION_STA_SUCCESS         0
#define BDB_COMMISSION_STA_IN_PROGRESS     1
#define BDB_COMMISSION_STA_NO_NETWORK      3

/* bdb state */
/* BDB_STATE_IDLE (0) is bdb_ctx.h's, included below. */
#define BDB_STATE_COMMISSIONING_BUSY       6

/* bdb event */
#define BDB_EVT_COMMISSIONING_START        2


#include "bdb_commission.h"

/* The context's type alone; bdb_ctx.h says why it is a header of its own. */
#include "bdb_ctx.h"


/*
 * g_bdbCtx and g_zbInfo are word-accessed by the code below --
 * g_bdbCtx.clusterList is written with a single store -- and -fpack-struct
 * gives these types alignment 1, so without the promise GCC breaks every
 * pointer store into four byte stores. Both are declared plain (g_bdbCtx in
 * sdk_bdb.h, g_zbInfo in zb_info.h); each unit here that reads one redeclares
 * it aligned(4) as its own alignment view.
 */
#include "sdk_bdb.h"            /* g_bdbCtx, for BDB_STATE_GET */

#define g_bdbAttrs   (g_zbInfo.bdbAttr)

#define BDB_STATE_GET()   (g_bdbCtx.state)

#endif /* BDB_TYPES_H */
