/*
 * zcl_scene_find.c -- the scene table lookup.
 *
 * In its own file because it is parked and other placed functions call it: a
 * parked function beside a registered one is a local symbol whose section the
 * link discards, and the caller then fails to link. Externally it resolves to
 * its absolute address instead.
 *
 * What it does: search by endpoint, group and scene id, copy the entry out
 * through pOut when one is given, return the index or -1. Nine call sites reach
 * it, which is what made it the first thing tools/callscan.py pointed at.
 * Telink's function of the same name returns a pointer and has no
 * out-parameter, so this is the vendor's.
 *
 * Round 129 settled the alignment. The firmware reads groupId at +2 with a
 * halfword load, which it can only do knowing the table is 4-aligned, and with
 * the attribute on g_zcl_sceneTab this build emits the same
 * `tloadrh r2, [r2, #2]'. The attribute is therefore right on direct evidence --
 * but it makes this function *smaller*, 108 bytes against the 120 wanted, so
 * what is missing is work rather than addressing.
 *
 * The mixture of a walking pointer (used, endpoint, sceneId) and an indexed
 * access with a multiply (groupId, and the memcpy source) is the optimiser's,
 * not the vendor's: the source indexes everything and GCC strength-reduces all
 * but the halfword read, which needs the aligned base. Rounds up to 585 read
 * it as the vendor's idiom and wrote it out by hand.
 *
 * BYTE-EXACT (round 586), 120 bytes. Every field is read through the index,
 * `g_zcl_sceneTab[i]', in a plain `for' loop; GCC itself introduces the
 * walking pointer the image uses for used, endpoint and sceneId, and keeps the
 * multiply for groupId and the copy. The hand-written walking pointer of
 * rounds 129-585 (104 and then 112 bytes, 97-106 differing) left GCC two
 * induction variables to reconcile and it rematerialised the arguments
 * instead of keeping all four live, which is what the missing saves of r8-r10
 * were.
 *
 * NOT THE SDK'S VERSION. The mirror has zcl_scene_findEntry at zcl_scene.c:139
 * and it is a different function: three parameters, returning `zcl_sceneTable_t
 * *' -- a pointer to the entry it found, or NULL.
 *
 * This firmware's takes four and returns an index. The fourth is an optional
 * output buffer: the image tests it against zero, and when it is non-null
 * copies fifty bytes -- one whole scene entry -- into it before returning. The
 * index comes back zero-extended from a u8, with -1 for not-found.
 *
 * That is a real difference in the product, not a reading error. The relevant
 * instructions are `tmov r9, r3' saving the fourth argument across the loop,
 * `tcmp r9, r3' against zero, and `tmovs r2, #50' before the call to memcpy.
 * Returning an index rather than a pointer also explains why zcl_scene_clearEntry
 * here takes an index where the vendor's takes a pointer -- the two go together.
 *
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


/*
 * Round 173 read the whole function rather than the parts that differed, and
 * corrected one thing. The firmware narrows the loop index to eight bits
 * at the *top* of every iteration, before it has tested anything -- the value is
 * only ever used by the return, so computing it sixty times looks pointless and
 * is exactly what the listing shows. Hoisting it into the loop body here
 * reproduces that and takes the function from 104 bytes to 112 against the
 * firmware's 120.
 *
 * The differing count went up doing so, 97 to 106, and the change was kept. A
 * count is a summary; the sign-extension at the loop head is a fact visible in
 * the disassembly. Round 171 made the same call over ZCL_MAX_SCENE_EXT_FIELD_SIZE
 * and for the same reason.
 *
 * The narrowing is a zero-extension, `tshftls r4, r2, #24; tshftrs r4, r4,
 * #24' at 0x9eda, so the index is a u8; it was an s8 here until the listing
 * was read for the shift (a `tasrs' in this build). The index never exceeds
 * 59, so the two return the same value.
 *
 * Also settled: the out-parameter receives the whole fifty-byte table entry,
 * `used' and `endpoint' included, not the forty-eight-byte scene body. The
 * memcpy length in the image is 50.
 */
s32 zcl_scene_findEntry(u8 endpoint, u16 groupId, u8 sceneId, void *pOut)
{
	int i;

	for(i = 0; i < ZCL_SCENE_TABLE_NUM; i++){
		u8 idx = (u8)i;

		if(g_zcl_sceneTab[i].used && g_zcl_sceneTab[i].endpoint == endpoint
		   && g_zcl_sceneTab[i].scene.groupId == groupId
		   && g_zcl_sceneTab[i].scene.sceneId == sceneId){
			if(pOut){
				memcpy(pOut, &g_zcl_sceneTab[i], ZCL_SCENE_ENTRY_SIZE);
			}
			return idx;
		}
	}

	return -1;
}
