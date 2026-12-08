/*
 * zcl_tuya.c -- registering Tuya's manufacturer-specific cluster.
 *
 * zclClusterList names one registerFunc per cluster, and this is 0xE000's. It
 * does the same as every other cluster's -- hand the endpoint, attribute table
 * and application callback to zcl_registerCluster along with the cluster's own
 * command handler -- and one thing besides: it records the endpoint in
 * appSrcEndpoint, which the rest of the application uses as "our endpoint"
 * rather than carrying the constant around. That is why this cluster's
 * registration is the one that does it: nothing else needs to.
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
#include "sdk_zcl.h"
#include "app_runtime.h"
#include "app_zcl_tables.h"

typedef u8 (*cluster_cmdHdlr_t)(void *pInMsg);


/* Register the Tuya cluster (0xE000) on endpoint, and record the endpoint as
 * appSrcEndpoint. */
u8 zcl_tuyaRegister(u8 endpoint, u16 manuCode, u8 attrNum,
                    const zclAttrInfo_t *attrTbl, cluster_forAppCb_t cb)
{
	appSrcEndpoint = endpoint;

	return zcl_registerCluster(endpoint, ZCL_CLUSTER_TUYA_PRIVATE, manuCode,
	                           attrNum, attrTbl, zcl_tuya_cmdHandler, cb);
}

/* Both names denote the single registration body at 0x12e24. */
extern __typeof__(zcl_tuyaRegister) tuyaCluster_register
    __attribute__((alias("zcl_tuyaRegister")));
