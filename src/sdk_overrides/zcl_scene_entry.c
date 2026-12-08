/*
 * zcl_scene_entry.c -- adding and removing one scene.
 *
 * 0xa04c and 0xa0b0, 100 and 36 bytes. The two halves of the scene table's
 * editing interface: store a scene body under an endpoint, and drop a scene by
 * group and identifier.
 *
 * zcl_scene_addSceneEntry is worth reading beside zcl_scene_copySceneEntry, because
 * it is the same write sequence done correctly. Both look the scene up, both
 * fall back to scanning for a free slot, and both then set `used', set the
 * endpoint and memcpy forty-eight bytes into the entry. The difference is which
 * index they write at:
 *
 *   this function      the found index, or the free slot's index
 *   zcl_scene_copySceneEntry    the *source* index, in both cases
 *
 * In this function the free-slot scan leaves the index in the same register the
 * lookup would have left it in, and the shared write block uses it. In
 * zcl_scene_copySceneEntry the scan leaves the slot in a different register and the
 * write block still reads the lookup's. That is independent corroboration of
 * round 159's reading of the copy bug: the correct pattern exists two hundred
 * and forty bytes earlier in the same object, so the copy is not a different
 * design, it is this one with the index handling broken.
 *
 * Both functions are BYTE-EXACT (zcl_scene_addSceneEntry since round 587).
 *
 * The free-slot scan is the vendor's usual shape -- a `for' over an eight-bit
 * counter that records the slot in `idx' and breaks, then one `idx < 0' test
 * for the full table -- with one twist: the entry is subscripted through a
 * local copy of the table pointer, `p[i]', not `g_zcl_sceneTab[i]'. The
 * firmware narrows its counter to eight bits on every iteration and keeps a
 * second register walking the table, the walk stepped *before* the
 * `i == 60' exit test:
 *
 *     tadds   r0, #1
 *     tshftls r0, r0, #24
 *     tshftrs r0, r0, #24        ; logical: a u8 induction variable
 *     tadds   r3, #50
 *     tcmp    r0, #60
 *
 * Measured (round 587, bytes differing of 100):
 *
 *   g_zcl_sceneTab[i], break + idx test                  62 (narrowing lost)
 *   hand-walked pointer `p++', any loop shape             6 (step sunk past
 *                                                            the exit test)
 *   the same with likely(idx < 0) (round 586)            13
 *   p[i] through a local pointer, break + idx test        0
 *
 * Rounds 196-279 had already named the narrowing; the pointer walk found then
 * kept it but let GCC sink the step below the exit test, because a
 * hand-written increment is an original IV that ivopts leaves where the sink
 * pass put it, while the step ivopts derives from `p[i]' goes at the normal
 * position, ahead of the test.
 *
 * The -fno-tree-ch probe round 279 introduced was run here first and said
 * nothing -- identical output with and without -- which is the useful half of
 * that diagnostic: it separates "the source is wrong" from "the compiler
 * differs", and here it pointed at the source.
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
#include "sdk_string.h"
#include "zcl_scene_tab.h"
#include "sdk_zcl_const.h"

/*
 * zcl_sceneEntry_t (zcl_scene_tab.h, nested inside zclSceneEntry_t the way the
 * vendor declares it) is a scene table entry without its first two bytes --
 * everything from the group identifier onward. Callers hand this in already
 * assembled, which is why the add path is a single memcpy: `used' and
 * `endpoint' belong to the table and the rest belongs to the caller.
 */

/*
 * Store a scene, replacing one that already has the same group and identifier
 * or taking the first free slot. Fails only when the scene is new and the table
 * is full.
 */
status_t zcl_scene_addSceneEntry(u8 endpoint, zcl_sceneEntry_t *pScene)
{
	s32 idx;
	u8  i;
	zclSceneEntry_t *p;

	idx = zcl_scene_findEntry(endpoint, pScene->groupId,
	                          pScene->sceneId, 0);
	if(idx < 0){
		/*
		 * Subscripted through a local copy of the table pointer: written
		 * as g_zcl_sceneTab[i] the counter loses its eight-bit narrowing
		 * and the loop is 8 bytes longer. See the header.
		 */
		p = g_zcl_sceneTab;

		for(i = 0; i < ZCL_SCENE_TABLE_NUM; i++){
			if(!p[i].used){
				idx = i;
				break;
			}
		}

		if(idx < 0){
			return ZCL_STA_INSUFFICIENT_SPACE;
		}
	}

	g_zcl_sceneTab[idx].used = 1;
	g_zcl_sceneTab[idx].endpoint = endpoint;
	memcpy(&g_zcl_sceneTab[idx].scene.groupId, pScene, sizeof(zcl_sceneEntry_t));

	zcl_scene_updateAndSave(endpoint);

	return ZCL_STA_SUCCESS;
}

/*
 * Drop one scene. Unlike the add path this does not save the table -- the
 * caller does, once, after however many removals it is making.
 */
status_t zcl_scene_removeSceneEntry(u8 endpoint, u16 groupId, u8 sceneId)
{
	s32 idx;

	idx = zcl_scene_findEntry(endpoint, groupId, sceneId, 0);
	if(idx < 0){
		return ZCL_STA_NOT_FOUND;
	}

	zcl_scene_clearEntry(idx);

	return ZCL_STA_SUCCESS;
}
