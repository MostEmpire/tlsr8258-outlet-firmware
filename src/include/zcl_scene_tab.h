/*
 * zcl_scene_tab.h -- the scene table's shape, shared by the files that walk it.
 *
 * Sixty entries of fifty bytes at 0x8429d4. Both constants come off
 * zcl_scene_findEntry's loop (`adds r5, #50', `cmp r2, #60'), and two further
 * facts agree: the gap from the table to the next named object is exactly 3000
 * bytes, and zcl_sceneTable_save writes 3000 bytes of it to NV.
 *
 * Only the first five bytes are established. Nothing reconstructed so far reads
 * past them, so the rest is named for what it is.
 *
 * The functions are split across several files rather than one, and the reason
 * is linking rather than taste: a parked function sitting beside a registered
 * one is a local symbol whose section the link script discards, and anything
 * placed that calls it then fails to link. Given its own file the call is
 * external and resolves to the absolute address instead.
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
#ifndef ZCL_SCENE_TAB_H
#define ZCL_SCENE_TAB_H

#include "fw.h"

#define ZCL_SCENE_TABLE_NUM   60
#define ZCL_SCENE_ENTRY_SIZE  50

/*
 * THE VENDOR'S NESTING, adopted in round 220 from zcl_scene.h:339 and :117.
 *
 * This was modelled flat -- used, endpoint, groupId, sceneId and then 45 bytes
 * of payload -- and every offset was right. The vendor's is two structures:
 * a two-byte table header wrapping a 48-byte scene entry.
 *
 *     zcl_sceneTable_t          zcl_sceneEntry_t
 *       +0  used                  +0  groupId
 *       +1  endpoint              +2  sceneId
 *       +2  scene ---------->     +3  sceneName[8]
 *                                 +11 transTime
 *                                 +13 transTime100ms
 *                                 +15 extFieldLen
 *                                 +16 extField[32]
 *
 * Round 218 is the reason this is worth changing rather than annotating: a flat
 * model that computes the right addresses is not thereby the right model, and
 * the compiler can tell. `tl_zbshortAddrByIdx' had been parked for twenty
 * rounds over exactly that and went byte-exact the moment its structure was
 * declared the way the vendor declares it.
 *
 * app_scene.c reads the entry too, through a pointer cast of the store/recall
 * payload: extFieldLen at +15 and the On/Off value at extField[3], the offsets
 * the firmware writes. It once had a private copy declaring extField `[1]',
 * which made those reads undefined; it uses this one since round 580.
 */
#define ZCL_MAX_SCENE_NAME_LEN          8
#define ZCL_MAX_SCENE_EXT_FIELD_SIZE    32

typedef struct {
	u16 groupId;                                 /* +0  */
	u8  sceneId;                                 /* +2  */
	u8  sceneName[ZCL_MAX_SCENE_NAME_LEN];       /* +3  */
	u16 transTime;                               /* +11 */
	u16 transTime100ms;                          /* +13 */
	u8  extFieldLen;                             /* +15 */
	u8  extField[ZCL_MAX_SCENE_EXT_FIELD_SIZE];  /* +16 */
} zcl_sceneEntry_t;                              /* 48 */

typedef struct {
	u8 used;                   /* +0  */
	u8 endpoint;               /* +1  0xFE marks a slot that has been freed */
	zcl_sceneEntry_t scene;    /* +2  */
} zclSceneEntry_t;            /* 50 */

/*
 * The alignment is load-bearing. -fpack-struct makes the type's own alignment
 * 1, so without this GCC cannot assume anything about the address and reads
 * groupId at +2 as two bytes. The firmware uses a halfword load there, which it
 * can only do knowing the table is 4-aligned -- as it would in the translation
 * unit that defines it.
 */
extern zclSceneEntry_t g_zcl_sceneTab[ZCL_SCENE_TABLE_NUM]
                       __attribute__((aligned(4)));

nv_sts_t zcl_sceneTable_save(void);
nv_sts_t zcl_sceneTable_restore(void);
void zcl_scene_clearEntry(int index);
/*
 * Returns the index of the matching entry, or -1. The return is s32 rather than
 * s8 on the evidence of its callers: zcl_scene_copySceneEntry compares the result
 * against zero as a full word, which is what a wider return produces, while an
 * s8 return makes the caller re-narrow and test the sign bit. Widening it costs
 * zcl_scene_findEntry itself nothing.
 */
s32  zcl_scene_findEntry(u8 endpoint, u16 groupId, u8 sceneId, void *pOut);
void zcl_scene_updateSceneCntAttr(u8 endpoint);
void zcl_scene_updateAndSave(u8 endpoint);                              /* zcl_scene_tab.c */
u8   zcl_scene_findAllSceneByGroup(u8 endpoint, u16 groupId, u8 *sceneList); /* zcl_scene_list.c */

/* zcl_scene_tab.c. Declared so no caller takes the implicit `int' return,
 * which narrows every masked use of the result; -w hides that and only the
 * size shows (round 348). */
u8   zcl_scenesInit(void);

#endif
