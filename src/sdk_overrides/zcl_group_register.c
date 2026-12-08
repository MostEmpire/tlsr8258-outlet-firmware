/*
 * zcl_group_register.c -- registering the Groups cluster.
 *
 * 0x9188, and it is one call: hand zcl_registerCluster the cluster id, the
 * caller's attribute table, this cluster's command handler and the
 * application callback. Unlike the Scenes cluster there is nothing to restore
 * -- group membership lives in the APS group table, which the stack owns.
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
#include "sdk_zcl.h"
#include "sdk_zcl_clusters.h"
#include "zcl_lib.h"

#include "zcl_types.h"          /* zclAttrInfo_t */
#include "sdk_zcl_const.h"


/* Signature as zcl_group.h declares it, the SDK's own `arrtNum' spelling included. */
status_t zcl_group_register(u8 endpoint, u16 manuCode, u8 arrtNum,
                            const zclAttrInfo_t attrTbl[], cluster_forAppCb_t cb)
{
	return zcl_registerCluster(endpoint, ZCL_CLUSTER_GEN_GROUPS, manuCode,
	                           arrtNum, attrTbl, zcl_group_cmdHandler, cb);
}
