/*
 * zcl_scene_cnt.c -- publishing the number of scenes in use.
 *
 * Kept apart from zcl_scene_tab.c for a linking reason, not a tidiness one.
 * This function does not match yet, so it is parked; a parked function in the
 * same translation unit as a registered one is a local symbol whose section the
 * link script discards, and anything placed that calls it then fails to link.
 * In its own file the call is external and the absolute address supplies it.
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
#include "zcl_scene_tab.h"
#include "sdk_zcl_const.h"

/* zigbee/zcl/general/zcl_scene.h */
#define ZCL_ATTRID_SCENE_SCENE_COUNT  0x0000


/*
 * Recount the used entries and publish the total as the Scenes cluster's
 * SceneCount attribute. 0x9f24, two callers.
 *
 * The read at the top is not for the value -- the count it reads is thrown away
 * and recomputed from the table. It is there to find out whether the attribute
 * exists on this endpoint at all: if the get fails the function returns without
 * writing anything, so an endpoint with no Scenes cluster is left alone.
 *
 * Byte-exact since round 174, and the thing that had held it up for many rounds
 * was one line.
 *
 * `sceneCnt' is address-taken: its address goes to zcl_getAttrVal and again to
 * zcl_setAttrVal. An address-taken local cannot live in a register, so counting
 * with `sceneCnt++' inside the loop compiles to a load, an add and a store on
 * every one of sixty iterations. The firmware accumulates in a plain local and
 * stores the result once, which is why its loop needs one fewer callee-saved
 * register -- the difference an earlier note here blamed on the allocator
 * without asking why the allocator was short.
 *
 * Counting into the variable you will hand out, and counting into a register
 * and handing out the result, are not the same program.
 */
void zcl_scene_updateSceneCntAttr(u8 endpoint)
{
	u16 len = 0;
	u8  sceneCnt = 0;
	u8  cnt;
	zclSceneEntry_t *p;

	if(zcl_getAttrVal(endpoint, ZCL_CLUSTER_GEN_SCENES,
	                  ZCL_ATTRID_SCENE_SCENE_COUNT,
	                  &len, &sceneCnt) != ZCL_STA_SUCCESS){
		return;
	}

	cnt = 0;
	for(p = g_zcl_sceneTab; p != &g_zcl_sceneTab[ZCL_SCENE_TABLE_NUM]; p++){
		if(p->used){
			cnt++;
		}
	}
	sceneCnt = cnt;

	zcl_setAttrVal(endpoint, ZCL_CLUSTER_GEN_SCENES,
	               ZCL_ATTRID_SCENE_SCENE_COUNT, &sceneCnt);
}
