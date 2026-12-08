/*
 * zcl_scene_register.c -- bringing the Scenes cluster up.
 *
 * 0x9f8c. Three things in order: restore the table, register the cluster, and
 * publish the scene count.
 *
 * The first is defensive twice over. zcl_scenesInit already clears every slot
 * before reading NV, and this checks the read's status and clears them *again*
 * if it failed -- so a corrupt or unwritten NV item cannot leave a half-restored
 * table behind. That second clear is what makes zcl_scenesInit's return value
 * load-bearing.
 *
 * The count attribute is only published when registration succeeded, which is
 * the right order: writing an attribute of a cluster that failed to register
 * would have nowhere to go.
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

/* zcl_scenesInit's prototype is load-bearing here: without one the compiler
 * takes the implicit `int' return and narrows every masked use (round 348). */
#include "zcl_scene_tab.h"

#include "zcl_types.h"          /* zclAttrInfo_t */
#include "sdk_zcl_const.h"


/*
 * Register the Scenes cluster server: restore the scene table (cleared if the
 * NV read fails), register the cluster, and on success publish the scene
 * count. Returns the zcl_registerCluster status.
 */
status_t zcl_scene_register(u8 endpoint, u16 manuCode, u8 attrNum,
                            const zclAttrInfo_t attrTbl[], cluster_forAppCb_t cb)
{
	u8 status;
	int i;

	if(zcl_scenesInit()){
		for(i = 0; i < ZCL_SCENE_TABLE_NUM; i++){
			g_zcl_sceneTab[i].used = 0;
		}
	}

	status = zcl_registerCluster(endpoint, ZCL_CLUSTER_GEN_SCENES, manuCode,
	                             attrNum, attrTbl, zcl_scene_cmdHandler,
	                             cb);
	if(status == 0){
		zcl_scene_updateSceneCntAttr(endpoint);
	}

	return status;
}
