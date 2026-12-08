/*
 * zcl_scene_list.c -- every scene an endpoint holds in one group.
 *
 * 0x9fe8, 100 bytes. Named from the SDK rather than from behaviour: round 161
 * reconstructed this and called it `zcl_scene_sceneIdListGet', which described
 * it accurately, and round 171 found the SDK's zigbee/zcl/general/zcl_scene.c
 * declaring the same function as zcl_scene_findAllSceneByGroup. A vendor's own
 * name beats an invented one even when the invented one reads better, because
 * the next person reading the SDK alongside this tree should not have to notice
 * they are the same thing.
 *
 * Walks the scene table and writes the scene identifier of
 * each entry that is in use and matches the endpoint and group, returning how
 * many were written. The caller supplies the array and is trusted to have made
 * it big enough; sixty entries is the most the table can hold, and the one
 * caller -- zcl_scene_copySceneEntry, for the "all scenes in the group" mode of Copy
 * Scene -- passes a sixty-byte buffer.
 *
 * The loop is the same shape as zcl_scene_removeAllSceneEntry's, and for the
 * same reason: it carries an index and a running pointer at once, reading
 * `used', `endpoint' and `sceneId' through the pointer but `groupId' through
 * `g_zcl_sceneTab + 50 * i'. groupId is a halfword at +2, and only the indexed
 * form gives the compiler a base whose alignment it knows.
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
#include "zcl_scene_tab.h"

/*
 * Write into sceneList the scene id of every in-use entry for endpoint and
 * groupId; return how many. sceneList must hold ZCL_SCENE_TABLE_NUM bytes.
 */
u8 zcl_scene_findAllSceneByGroup(u8 endpoint, u16 groupId, u8 *sceneList)
{
	u8 i;
	u8 count = 0;

	for(i = 0; i < ZCL_SCENE_TABLE_NUM; i++){
		if(g_zcl_sceneTab[i].used == 0){
			continue;
		}
		if(g_zcl_sceneTab[i].endpoint != endpoint){
			continue;
		}
		if(g_zcl_sceneTab[i].scene.groupId != groupId){
			continue;
		}
		sceneList[count] = g_zcl_sceneTab[i].scene.sceneId;
		count++;
	}

	return count;
}
