/*
 * zcl_scene_copy.c -- ZCL Copy Scene.
 *
 * 0xa13c, 420 bytes. Called zcl_scene_copyScene until round 172, which found the
 * SDK defining two different functions: zcl_scene_copyScene is the *sender*,
 * which builds a Copy Scene command and transmits it and which this firmware
 * does not contain at all, while zcl_scene_copySceneEntry is the table worker
 * this address holds -- same signature, same sixty-byte sceneList, same
 * mode-bit test. Naming it after the sender was a plausible guess that pointed
 * at the wrong half of the cluster.
 *
 * THIS FUNCTION DOES NOT COPY ANYTHING, AND THAT IS DELIBERATE HERE.
 *
 * The destination entry is looked up, the table is checked for room, and then
 * the write goes to the *source* entry's index -- `srcIdx', the only index the
 * function ever computes. The entry it writes is the copy `zcl_scene_findEntry'
 * just filled from that same source entry, so the source is rewritten with
 * itself and the destination group and scene receive nothing. The free slot
 * found when the destination is missing is discarded; that search establishes
 * only whether a slot exists, so that the command can fail with
 * INSUFFICIENT_SPACE when the table is full.
 *
 * The visible effect is that Copy Scene reports success and does nothing,
 * except on a full table where it reports failure and does nothing.
 *
 * This is reconstructed as the firmware behaves, not as the specification says
 * it should. The goal is behavioural equivalence with the original image, so
 * the defect is reproduced and documented rather than corrected. Anyone reading
 * this to fix a product rather than to match an image wants `srcIdx' replaced
 * by the destination index -- the existing entry's when the second lookup finds
 * one, the free slot's when it does not -- and the group and scene identifiers
 * in the copied entry replaced with the destination's.
 *
 * Confirmed by disassembly in round 159: `r9' is assigned exactly once, from
 * the from-group lookup, and both paths out of the destination lookup reach the
 * same write.
 *
 * Parked at 436 bytes against 420, 312 differing. One real finding came out of
 * getting there: zcl_scene_findEntry returns s32, not s8. The firmware compares
 * its result against zero as a full word, where a declared s8 return makes this
 * compiler re-narrow to eight bits and test the sign bit instead. Widening the
 * declaration removes the narrowing and does not change zcl_scene_findEntry's
 * own code at all, so nothing was traded for it.
 *
 * What remains is register allocation in the counting loop: the firmware gets
 * one zero register to serve as both the loop index and the shortfall counter,
 * where this build materialises the zero twice and shuffles the endpoint
 * between registers around it.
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
 * The Copy Scene payload. Seven bytes on the wire; -fpack-struct is what lets
 * the two group identifiers sit on odd offsets, and the firmware reads both a
 * byte at a time as a result.
 */
typedef struct {
	u8  mode;            /* +0 */
	u16 groupIdFrom;     /* +1 */
	u8  sceneIdFrom;     /* +3 */
	u16 groupIdTo;       /* +4 */
	u8  sceneIdTo;       /* +6 */
} copyScene_t;    /* 7 */

/* Bit 0 of the mode: copy every scene in the from-group rather than the one
 * named by sceneIdFrom. The scene identifiers are then reused unchanged, which
 * is why the destination scene id is only read on the other path. */
#define ZCL_SCENE_COPY_ALL            0x01


/*
 * ROUND 508 SURVEY, not an attempt. 444 bytes against the image's 420 (436
 * since the type fixes recorded below), and being OVER is what makes this
 * one matter: funcbuild cannot substitute a function that does not fit its
 * slot, so this C has never executed.
 *
 * All five call targets match the image in target and in count --
 * zcl_scene_findEntry four times, plus zcl_scene_updateAndSave,
 * zcl_scene_findAllSceneByGroup, memset and memcpy -- so no work is
 * missing. Round 507 is the reminder that this licenses nothing about WHEN
 * they are called; the block graph is at cfg.py 0xa13c 420, twenty-eight
 * blocks, and has not been checked against this build edge for edge yet.
 * That is the first thing to do.
 *
 * The first 56 instructions agree exactly. Divergence begins at 0xa1b2, at
 * the head of the first loop, and it is register pressure: the image sets
 * up with `tmov r9, r5' and `tmov r6, r10' where this build needs four
 * instructions to shuffle a third value through r3 and r10. Four bytes
 * there, and it cascades -- 158 of 214 rows differ after it.
 *
 * cfgcmp.py puts numbers on it: 27 blocks and 41 edges in the image, 28 and
 * 43 here, so this build has one block and two edges the image does not.
 * Block by block, the first FIVE agree exactly and there are then three
 * separate divergences:
 *
 *   0xa1b0  image 4 instructions, this build 6
 *   0xa1f0  image 4 instructions, this build 6
 *   0xa21a  onwards, the block order itself diverges
 *
 * Both of the first two are the same thing: the image overwrites r10 with a
 * single `tmov r10, r6' where this build swaps r6 and r10 through r3 in
 * three. That is one more value live than the image carries, and it is the
 * third function this round to differ for exactly that reason -- see
 * reportAttrTimerCb in zcl_reporting.c, which spills for the same cause.
 *
 * CONFIRMED FROM THE IMAGE while reading it: ZCL_SCENE_TABLE_NUM is 60 and
 * the entry stride is 50 bytes -- `tmovs r3, #60' at 0xa210 and `tadds r3,
 * #50' at 0xa20a. Both match what zcl_scene_tab.h already says, so the
 * model is not in question.
 *
 * THE tjgt AT 0xa216 IS NOT A SEMANTIC DIFFERENCE. The image compares
 * `needed' against the free count with a signed branch where this build used
 * to emit an unsigned `tjhi'. Both operands are 0..60, so signed and unsigned
 * agree on every value either can take. What produced the signed branch was
 * the type of the right-hand side: the image does no narrowing after
 * `60 - used', so the free count is an int expression and not a stored u8,
 * and int arithmetic that could go negative is why GCC keeps the signed
 * compare. Writing it as `needed > ZCL_SCENE_TABLE_NUM - usedNum' reproduces
 * the image's `tsubs; tcmp; tjgt' (440 -> 436 bytes, 315 -> 312 differing).
 * The used-entry counter itself is narrowed with `tshftls #24; tshftrs #24',
 * a logical shift, so it is a u8 as declared.
 *
 * The same round matched two other spellings to the image. srcIdx is s32:
 * the image keeps zcl_scene_findEntry's result as a full word (`tmov r9, r0'
 * at 0xa2a4), tests it with `tjlt' and multiplies it unnarrowed (444 -> 440
 * bytes, 322 -> 316). And the two destination lookups test `== -1' (`tadds
 * r0, #1' at 0xa1d6 and 0xa242), which GCC cannot derive from `< 0'; the two
 * source lookups really are `tjlt' and keep `< 0' (316 -> 315). findEntry
 * returns only -1 or 0..59, so all of these are spellings, not behaviour.
 *
 * Round 587: 436 -> 428 bytes, 312 -> 189 differing, from a beam search
 * over hints: unlikely() on the free-space refusal puts everything up to the
 * copy loop in the image's layout (the first 88 rows agree). What is left is
 * the copy loop's rotation: the image enters it at the memset and source
 * lookup, laid out last, with the "copy all" arm's sceneIdList[i] load
 * placed straight before the destination lookup it joins. Measured, no
 * closer: the sceneIdTo choice as an if/else, with likely() or unlikely()
 * (184-196), likely() on the ternary (196, and no further hint helps), and
 * the destination lookup written as two calls (444 bytes).
 *
 * Round 589: 189 -> 1 differing, the image's 420 bytes. Three changes, all
 * spellings. The copy is `memcpy(&tab[srcIdx].scene, &entry.scene,
 * sizeof(zcl_sceneEntry_t))' -- the whole member, not from its first field
 * (97 differing, 432 bytes): the image forms that destination as its own
 * pool constant, tab + 2. The free-slot search is a do-while that jumps
 * straight to the write on a free slot and falls into the refusal (5 at
 * 420): a `for' with break and `p == pEnd' after it peels the first slot
 * (100), and the `for' with the goto is 60. And usedNum is declared ahead of
 * p (1). Left: the free loop's latch compares `pEnd, p' where the image has
 * `p, pEnd'. No closer: `pEnd != p', `p < pEnd', the end as
 * `&g_zcl_sceneTab[60]', a separate pointer q (declared in each of eight
 * places), pEnd's declaration in each of seven places, `++p != pEnd', the
 * counting loop as a do-while or with its zero placed differently, and an
 * inline getFreeEntry() helper with a pointer (107) or an index (205).
 * Removing the unlikely() on the space refusal is still 298.
 * Remaining difference is compiler-only (round 590): register-only: the same
 * calls, data accesses, constants and decisions; only registers, scheduling or
 * block order differ.
 */
status_t zcl_scene_copySceneEntry(u8 endpoint, copyScene_t *pCopyScene)
{
	u8  sceneIdList[ZCL_SCENE_TABLE_NUM];
	zclSceneEntry_t *pEnd;
	u8  usedNum;
	zclSceneEntry_t *p;
	u8  sceneNum;
	u8  needed;
	u8  i;

	memset(sceneIdList, 0, sizeof(sceneIdList));

	if(pCopyScene->mode & ZCL_SCENE_COPY_ALL){
		sceneNum = zcl_scene_findAllSceneByGroup(endpoint, pCopyScene->groupIdFrom,
		                                    sceneIdList);
		if(sceneNum == 0){
			return ZCL_STA_INVALID_FIELD;
		}
	}else{
		if(zcl_scene_findEntry(endpoint, pCopyScene->groupIdFrom,
		                       pCopyScene->sceneIdFrom, 0) < 0){
			return ZCL_STA_INVALID_FIELD;
		}
		sceneIdList[0] = pCopyScene->sceneIdFrom;
		sceneNum = 1;
	}

	/*
	 * How many of the scenes to be copied have no entry at the destination
	 * yet. Each of those would need a slot of its own.
	 */
	needed = 0;
	for(i = 0; i < sceneNum; i++){
		if(zcl_scene_findEntry(endpoint, pCopyScene->groupIdTo,
		                       sceneIdList[i], 0) == -1){
			needed++;
		}
	}

	pEnd = &g_zcl_sceneTab[ZCL_SCENE_TABLE_NUM];

	usedNum = 0;
	for(p = g_zcl_sceneTab; p != pEnd; p++){
		if(p->used != 0){
			usedNum++;
		}
	}

	/* unlikely(): the image's refusal is out of line (round 587) */
	if(unlikely(needed > ZCL_SCENE_TABLE_NUM - usedNum)){
		return ZCL_STA_INSUFFICIENT_SPACE;
	}

	for(i = 0; i < sceneNum; i++){
		zclSceneEntry_t entry;
		s32 srcIdx;
		u8 sceneIdTo;

		memset(&entry, 0, sizeof(entry));

		srcIdx = zcl_scene_findEntry(endpoint, pCopyScene->groupIdFrom,
		                             sceneIdList[i], &entry);
		if(srcIdx < 0){
			continue;
		}

		sceneIdTo = (pCopyScene->mode & ZCL_SCENE_COPY_ALL) ? sceneIdList[i]
		                                              : pCopyScene->sceneIdTo;

		if(zcl_scene_findEntry(endpoint, pCopyScene->groupIdTo, sceneIdTo, 0) == -1){
			/*
			 * No entry at the destination, so one must be free. The slot
			 * found here is never used -- see the note at the top of the
			 * file -- and only its existence is acted on. A do-while (the
			 * table is never empty) jumping out on the first free slot is
			 * the image's loop; see the round 589 note above.
			 */
			p = g_zcl_sceneTab;
			do{
				if(p->used == 0){
					goto FOUND;
				}
				p++;
			}while(p != pEnd);
			return ZCL_STA_INSUFFICIENT_SPACE;
		}
FOUND:
		g_zcl_sceneTab[srcIdx].used = 1;
		g_zcl_sceneTab[srcIdx].endpoint = endpoint;
		memcpy((u8 *)&g_zcl_sceneTab[srcIdx].scene, (u8 *)&entry.scene,
		       sizeof(zcl_sceneEntry_t));
	}

	zcl_scene_updateAndSave(endpoint);

	return ZCL_STA_SUCCESS;
}
