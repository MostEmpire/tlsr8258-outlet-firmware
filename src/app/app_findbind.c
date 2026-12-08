/*
 * app_findbind.c -- what happens when finding & binding succeeds.
 *
 * bdb_appCb_t.bdbFindBindSuccessCb. The binding itself has already been made by
 * the stack; all this does is tell the other node to stop identifying, by
 * sending it an Identify command with a time of zero.
 *
 * The destination is built from scratch each time rather than kept around: a
 * short address with an endpoint, on the Home Automation profile.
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
#include "sdk_string.h"
#include "sdk_zcl_clusters.h"
#include "app_bdb.h"
#include "sdk_aps.h"
#include "af_profiles.h"
#include "app_zcl_tables.h"

#define IDENTIFY_STOP                0

/* zb_af.h */
#include "af_types.h"           /* epInfo_t */

/* bdb.h */
#include "bdb_commission.h"
#include "sdk_zcl.h"


/*
 * The second parameter is inferred rather than observed here: this function
 * never reads it, so its own bytes are the same either way. What says it exists
 * is the caller. bdb_binding's tail at 0x0daa8 loads
 * g_bdbCtx.simpleDesc->endpoint into r1 immediately before the indirect call --
 * a dead load GCC would not emit -- so the callback type in this build is
 * (findBindDst_t *, u8) where the SDK declares (findBindDst_t *).
 *
 * The same shape turned up in round 87: bdb_appCb_t's fifth callback also takes
 * an endpoint. Whoever adapted this SDK passed the endpoint to the application
 * in both places.
 */
void app_bdbFindBindSuccessCb(findBindDst_t *pDstInfo, u8 srcEndpoint)
{
	epInfo_t dstEpInfo;

	memset(&dstEpInfo, 0, sizeof(dstEpInfo));

	dstEpInfo.dstAddrMode = APS_SHORT_DSTADDR_WITHEP;
	dstEpInfo.dstAddr.shortAddr = pDstInfo->addr;
	dstEpInfo.dstEp = pDstInfo->endpoint;
	dstEpInfo.profileId = HA_PROFILE_ID;

	zcl_identify_identify(APP_ENDPOINT, &dstEpInfo, 0, zcl_seqNum++,
	                      IDENTIFY_STOP, MANUFACTURER_CODE_NONE);
}
