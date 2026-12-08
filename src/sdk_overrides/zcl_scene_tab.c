/*
 * zcl_scene_tab.c -- the scene table lookup, as this firmware has it.
 *
 * Found by tools/callscan.py: nine call sites reach 0x9eac and nothing named
 * it. Reading the loop gives both the table's shape and the function's job, and
 * neither matches the SDK.
 *
 *   adds r5, #50      the entry stride
 *   cmp  r2, #60      the entry count
 *
 * The SDK's ZCL_SCENE_TABLE_NUM is 8. Sixty entries of fifty bytes is 3000
 * bytes of scene table, which is a lot for a plug, but the two constants are
 * read straight off the loop and the mirror's CONFIG now carries the 60.
 *
 * The signature differs from the SDK's too, which is why round 119's byte
 * search found 22 of 24 scene functions absent from the image: Telink's
 * zcl_scene_findEntry returns a pointer to the entry, and this one returns its
 * *index* and copies the entry into a caller-supplied buffer when one is given.
 * A caller that only wants to know whether the scene exists passes null.
 *
 * The four fields the search compares are the first five bytes of an entry, and
 * only those are established here -- the remaining 45 bytes are whatever the
 * scene payload is, and nothing in this function looks at them.
 *
 * The table's address is confirmed twice over: the literal at 0x9f20 points at
 * 0x8429d4, and the gap from there to the next named object is exactly 3000
 * bytes, which is 60 x 50. reportingTab ends four bytes before it, so the two
 * tile without a gap.
 *
 * Parked, not registered: 100 of 120 bytes differ. The prologue matches for
 * five instructions and the parameter widths are settled by it -- endpoint and
 * sceneId zero-extend from 8 bits and groupId from 16, so all three are
 * unsigned. What does not match is the loop's induction variable. The firmware
 * narrows the counter to a byte on every iteration and returns that, which is
 * neither of the two obvious spellings: `u8 i' compiles to 124 bytes and
 * `int i' to 116, against the 120 wanted, and casting the return changes
 * nothing in either. Something between the two is right and has not been found.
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
#include "sdk_drv_nv.h"
#include "sdk_string.h"

#include "zcl_scene_tab.h"
#include "sdk_zcl_const.h"

#define NV_ITEM_SCENE_TAB   0x80

/*
 * The scene table's two NV halves, found by callscan at 0x7764 and 0x7784.
 * Both are four arguments and a call:
 *
 *   nv_flashWriteNew(1, 7, 0x80, 3000, (u8 *)g_zcl_sceneTab)
 *   nv_flashReadNew (1, 7, 0x80, 3000, (u8 *)g_zcl_sceneTab)
 *
 * The 3000 is a third independent statement of the table's size, after the
 * loop constants in zcl_scene_findEntry and the gap to the next symbol.
 *
 * Module 7, NV_MODULE_KEYPAIR, is the one the SDK gives four sectors instead of
 * one, which is what a 3000-byte item needs -- and it is why 0x7C000-0x80000 is
 * programmed on a working part. The vendor stores the scene table there, beside
 * the key pairs (libzb/ss_apsSecurityME.c), not under NV_MODULE_ZCL as the SDK's
 * zcl_nv.c does. Round 113 read that region as only the link-key store because
 * of the module's name. See the note in tools/factory.py.
 */
nv_sts_t zcl_sceneTable_save(void)
{
	return nv_flashWriteNew(1, NV_MODULE_KEYPAIR, NV_ITEM_SCENE_TAB,
	                 sizeof(g_zcl_sceneTab), (u8 *)g_zcl_sceneTab);
}

/* Read the table back from NV and return the NV status; zcl_scenesInit passes
 * it on, and zcl_scene_register clears the table again when it is not success. */
nv_sts_t zcl_sceneTable_restore(void)
{
	return nv_flashReadNew(1, NV_MODULE_KEYPAIR, NV_ITEM_SCENE_TAB,
	                sizeof(g_zcl_sceneTab), (u8 *)g_zcl_sceneTab);
}

/*
 * Clear one entry and write the table back. Found at 0x9e84 with two callers.
 *
 * The free marker is not just `used = 0'. The endpoint is set to 0xFE, which is
 * not a valid ZigBee endpoint, and the remaining 48 bytes are zeroed -- so a
 * freed slot carries a deliberate poison value rather than whatever the old
 * scene left behind. That the memset starts at +2 and runs 48 bytes is also an
 * independent check on zcl_scene_tab.h's layout: 2 + 48 is the 50-byte stride.
 *
 * The index is an `int'. Writing `u8' costs four bytes: the firmware multiplies
 * the incoming register by 50 with no narrowing at all, which is what a wider
 * parameter produces. Nothing else about the function moved -- the pointer and
 * struct spellings of the body both give the same code.
 */
void zcl_scene_clearEntry(int index)
{
	zclSceneEntry_t *e = &g_zcl_sceneTab[index];

	g_zcl_sceneTab[index].used = 0;
	e->endpoint = 0xfe;
	memset(&e->scene.groupId, 0, ZCL_SCENE_ENTRY_SIZE - 2);

	zcl_sceneTable_save();
}


/*
 * 0x9f7c, three callers, sixteen bytes: refresh the count attribute and then
 * persist the table. The two always go together after a scene is added or
 * removed, and this is the pair given a name of its own so each caller is one
 * call rather than two.
 */
void zcl_scene_updateAndSave(u8 endpoint)
{
	zcl_scene_updateSceneCntAttr(endpoint);
	zcl_sceneTable_save();
}

/*
 * 0xa0b0: remove one scene, addressed the way the over-the-air command
 * addresses it -- by endpoint, group and scene id rather than by index. Returns
 * the ZCL status the command handler sends back, so a request to remove a scene
 * that is not there answers NOT_FOUND rather than succeeding quietly.
 *
 * The find is called with a null output pointer: the caller wants the index,
 * not the entry.
 *
 * Parked at 40 bytes against 36. The body is right -- every instruction of the
 * firmware's is accounted for -- and none of the usual levers closes the four:
 * the index as s8, s16, s32 or int, the status as u8 or int, and the two arms
 * as an if/else or an early return all give the same 40.
 */
static __attribute__((used)) u8 zcl_scene_removeEntry(u8 endpoint, u16 groupId,
                                                     u8 sceneId)
{
	s16 idx = zcl_scene_findEntry(endpoint, groupId, sceneId, 0);
	u8 status = ZCL_STA_NOT_FOUND;

	if(idx >= 0){
		zcl_scene_clearEntry(idx);
		status = ZCL_STA_SUCCESS;
	}

	return status;
}

/*
 * 0x9e64: bring the table up at boot. Mark every slot free, then read whatever
 * was saved back over it.
 *
 * The clear is not redundant. zcl_sceneTable_restore is a plain NV read, and if the
 * item has never been written -- a plug that has never been given a scene --
 * the read leaves the buffer untouched, so without the clear the table would
 * come up as whatever RAM happened to hold. Clearing only the `used' byte of
 * each entry is enough, since nothing looks at the rest of a free slot.
 */
u8 zcl_scenesInit(void)
{
	int i;

	for(i = 0; i < ZCL_SCENE_TABLE_NUM; i++){
		g_zcl_sceneTab[i].used = 0;
	}

	return zcl_sceneTable_restore();
}

/*
 * 0x9fe8: collect the scene ids belonging to one group on one endpoint, writing
 * them into the caller's buffer and returning how many there were. This is what
 * answers a Get Scene Membership request.
 *
 * It uses the same mixed addressing as zcl_scene_findEntry -- a walking pointer
 * for used, endpoint and sceneId, but an indexed access with a multiply for
 * groupId. Seeing the same idiom in two independent functions says it is how
 * the vendor's source is written rather than a one-off of the optimiser.
 *
 * Parked at 28 of 100 bytes differing, with the size exact and every
 * instruction accounted for. The two divergences are both scheduling: the
 * firmware loads the table pointer before zeroing the counter where this build
 * does it the other way round, and in the loop's increment it steps the pointer
 * before testing the index where this build tests first. Writing the comma
 * expressions in the firmware's order changes nothing -- GCC schedules these
 * itself -- and reordering the declarations makes it worse (61 differing).
 *
 * Round 133 tried the other axis: tools/flagsweep.py over every -O2 flag that
 * can move a block or change register allocation, including the IRA knobs.
 * Thirty-odd candidates, and not one made the target match while keeping the
 * five functions that already do. So the difference is not a compiler setting
 * either, and the scheduling ceiling stands.
 */
static __attribute__((used)) u8 zcl_scene_getSceneMembership(u8 endpoint,
                                        u16 groupId, u8 *pSceneList)
{
	zclSceneEntry_t *e;
	u8 cnt = 0;
	int i;

	for(i = 0, e = g_zcl_sceneTab; i < ZCL_SCENE_TABLE_NUM; i++, e++){
		if(e->used == 0){
			continue;
		}
		if(e->endpoint != endpoint){
			continue;
		}
		if(g_zcl_sceneTab[i].scene.groupId != groupId){
			continue;
		}

		pSceneList[cnt] = e->scene.sceneId;
		cnt++;
	}

	return cnt;
}


/*
 * 0xa04c: add a scene, or overwrite the one that is already there.
 *
 * The lookup comes first: if this endpoint already holds that group and scene,
 * the existing slot is reused, so re-sending a scene edits it rather than
 * filling the table with duplicates. Only when the lookup fails does it hunt
 * for a free slot, and only then can it run out and answer
 * INSUFFICIENT_SPACE (0x89).
 *
 * The payload is copied wholesale: 48 bytes from the caller's buffer straight
 * over the entry from +2 on, which is groupId, sceneId and everything after.
 * So the caller's buffer is laid out as an entry minus its first two bytes, and
 * `used' and `endpoint' are the only fields this function sets itself.
 *
 * Parked. The size is exact at 100 bytes with both indices as `int' -- `u8'
 * gives 108 and the s8/int mixtures 96 or 112 -- and about eight bytes still
 * differ, all inside the eight instructions that write the entry. The firmware
 * stores `used' through a register offset from the table base and only then
 * forms a pointer for the rest; writing that as an explicit pointer, whether
 * before or after the first store, makes it worse rather than better (twelve
 * differing runs instead of seven, and the divergence starts earlier).
 */
static __attribute__((used)) u8 zcl_scene_addEntry(u8 endpoint, u8 *pScene)
{
	u16 groupId = pScene[0] | (pScene[1] << 8);
	int  idx = zcl_scene_findEntry(endpoint, groupId, pScene[2], 0);
	int  i;

	if(idx < 0){
		for(i = 0; i < ZCL_SCENE_TABLE_NUM; i++){
			if(g_zcl_sceneTab[i].used == 0){
				break;
			}
		}
		if(i == ZCL_SCENE_TABLE_NUM){
			return ZCL_STA_INSUFFICIENT_SPACE;
		}
	}else{
		i = idx;
	}

	g_zcl_sceneTab[i].used = 1;
	g_zcl_sceneTab[i].endpoint = endpoint;
	memcpy(&g_zcl_sceneTab[i].scene.groupId, pScene, ZCL_SCENE_ENTRY_SIZE - 2);

	zcl_scene_updateAndSave(endpoint);

	return ZCL_STA_SUCCESS;
}
