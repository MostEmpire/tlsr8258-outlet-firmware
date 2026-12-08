/*
 * app_time_sync.c -- asking the network what time it is.
 *
 * A read of the Time cluster's LocalTime attribute, repeated every five
 * minutes. The plug has no battery-backed clock, so this is the only way its
 * schedules know when they are.
 *
 * Where the read goes depends on whether anything is bound to the Time cluster.
 * If something is, the destination is left as "not present" and the binding
 * table decides; if nothing is, the request is aimed at the coordinator --
 * short address zero, endpoint one -- so an unbound plug still gets the time.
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
#include "sdk_zcl.h"
#include "app_time.h"
#include "app_runtime.h"
#include "zb_api_fns.h"
#include "sdk_aps.h"
#include "sdk_zcl_const.h"
#include "sdk_zcl_clusters.h"
#include "af_profiles.h"

#define COORDINATOR_SHORT_ADDR       0
#define COORDINATOR_ENDPOINT         1

#define DISABLE_DEFAULT_RSP          1
#define ZCL_FRAME_CLIENT_SERVER_DIR  0

/* Five minutes. */
#define TIME_SYNC_PERIOD_MS          300000

#include "af_types.h"           /* epInfo_t */


s32 app_timeSyncRequestCb(void *arg)
{
	epInfo_t dstEpInfo;
	/* Four bytes, not three: the count plus one id needs three, but the
	 * firmware clears the buffer with a single word store, which is what a
	 * four-byte array gives. */
	u8 readBuf[4];
	zclReadCmd_t *readCmd = (zclReadCmd_t *)readBuf;

	memset(readBuf, 0, sizeof(readBuf));
	memset(&dstEpInfo, 0, sizeof(dstEpInfo));

	/* Tested for *not* bound, which keeps the bound case inline the way the
	 * firmware has it. */
	if(zb_bindingTblSearched(ZCL_CLUSTER_GEN_TIME, appSrcEndpoint) == 0){
		dstEpInfo.dstAddrMode = APS_SHORT_DSTADDR_WITHEP;
		dstEpInfo.dstEp = COORDINATOR_ENDPOINT;
		dstEpInfo.dstAddr.shortAddr = COORDINATOR_SHORT_ADDR;
	}else{
		dstEpInfo.dstAddrMode = APS_DSTADDR_EP_NOTPRESETNT;
	}

	dstEpInfo.profileId = HA_PROFILE_ID;

	readCmd->numAttr = 1;
	readCmd->attrID[0] = ZCL_ATTRID_LOCAL_TIME;

	zcl_read(appSrcEndpoint, &dstEpInfo, ZCL_CLUSTER_GEN_TIME,
	         MANUFACTURER_CODE_NONE, DISABLE_DEFAULT_RSP,
	         ZCL_FRAME_CLIENT_SERVER_DIR, zcl_seqNum++, readCmd);

	return TIME_SYNC_PERIOD_MS;
}
