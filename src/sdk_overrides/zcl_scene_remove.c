/*
 * zcl_scene_remove.c -- clearing every scene an endpoint holds for one group.
 *
 * 0xa0d4, 104 bytes. The `524 bytes to the next symbol' that tools/extent.py
 * warns about is two functions, not one: this ends at 0xa138 and something else
 * starts at 0xa13c.
 *
 * The third parameter is the interesting one. An entry is cleared only when it
 * is in use, its endpoint matches, *and* this is non-zero, *and* its group
 * matches -- so passing zero makes the function do nothing at all. That is not
 * the reading a name like "remove all" would suggest, so it is named for what
 * it does rather than for what it might have been called.
 *
 * The three call sites agree with that reading. Two pass a literal 1. The third
 * walks a list of group identifiers and passes a computed comparison, so the
 * flag really is variable at run time and really can suppress the removal.
 *
 * The loop carries both an index and a pointer, and reads the group through the
 * index while reading everything else through the pointer. That is the
 * alignment note in zcl_scene_tab.h showing up in generated code: groupId is a
 * halfword at +2, and a halfword load needs a base the compiler knows is
 * aligned, which the running pointer is not and `g_zcl_sceneTab + 50 * i' is.
 *
 * BYTE-EXACT (round 586). The image prepares the third parameter on entry as
 *
 *     tshftls r7, r2, #24        ; the flag, low byte only
 *     tsubs   r3, r7, #1
 *     tsubcs  r7, r3             ; r7 = ((flag << 24) != 0)
 *
 * -- the flag normalised to 0 or 1 once, outside the loop -- and then tests
 * used, endpoint, flag, group, in that order. The source order that gives this
 * is with the flag test **last**: GCC folds `group && flag' (a test whose
 * operands are all plain variables, on the right of an &&) into a non-short-
 * circuit AND, which is what materialises the normalised flag, and the
 * reassociation pass then sorts the AND's operands so the parameter-only test
 * comes before the one that loads from memory. Written in the order it runs
 * (flag third), the same fold pairs it with the endpoint test instead and the
 * flag is tested ahead of the endpoint (36 bytes, rounds 585 and earlier).
 *
 * NOT THE SDK'S VERSION. Commit 0517062 has zcl_scene_removeAllSceneEntry at
 * zcl_scene.c:232 with the third parameter named `updateNV', and that version
 * clears every matching entry unconditionally, tracks whether it found any, and
 * calls zcl_scenesSave afterwards when the flag is set. This firmware's version
 * tests the flag *inside* the loop, gating the clear itself, and never saves --
 * the disassembly runs used / endpoint / flag / groupId and then calls
 * zcl_scene_clearEntry with the index, with the epilogue immediately after the
 * loop. So the flag controls removal here, not NV writing, and `removeEnable'
 * is the accurate name for this build even though the vendor's own source calls
 * the parameter something else.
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
 * Clear every scene of endpoint in groupId, when removeEnable is non-zero;
 * with removeEnable 0 nothing is removed. Each clear writes the table back to
 * NV (zcl_scene_clearEntry).
 */
void zcl_scene_removeAllSceneEntry(u8 endpoint, u16 groupId, u8 removeEnable)
{
	u8 i;

	for(i = 0; i < ZCL_SCENE_TABLE_NUM; i++){
		/* The flag is written last; the compiler tests it third (see above). */
		if(g_zcl_sceneTab[i].used && g_zcl_sceneTab[i].endpoint == endpoint
		   && g_zcl_sceneTab[i].scene.groupId == groupId && removeEnable){
			zcl_scene_clearEntry(i);
		}
	}
}
