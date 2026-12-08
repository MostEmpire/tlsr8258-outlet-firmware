/*
 * app_basic.c -- the Basic cluster callback and the setters that sit beside it.
 *
 * The callback itself does nothing: two instructions, `movs r0,#0; bx lr'. The
 * plug accepts no Basic commands, so every one is answered with SUCCESS and
 * ignored.
 *
 * What is packed in around it is more useful. Each of these is a single store
 * whose destination is what identifies it -- once the attribute storage was
 * named from the cluster tables, a function that does nothing but write to it
 * needs no other evidence. The three electrical setters write exactly the
 * attributes the coordinator receives from this plug.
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
#include "fw.h"
#include "sdk_string.h"
#include "app_zcl.h"
#include "app_attributes.h"


/* The Basic cluster's storage (appBasicAttrs_t, app_attributes.h). Offsets are
 * from the attribute table at 0x2d3e0: manufacturer name at +4 and model
 * identifier at +28, each a length-prefixed ZCL character string, and the
 * software build id at +52. In appElecAttrs_t voltage and current are
 * unsigned; the application interprets power as signed. */

extern appBasicAttrs_t appBasicAttrs __attribute__((aligned(4)));
extern appElecAttrs_t  appElecAttrs  __attribute__((aligned(4))); /* alignment view: this unit sees it 4-aligned */

u8 app_basicCb(void *pAddrInfo, u8 cmdId, void *cmdPayload)
{
	return 0;
}

/* p is a ZCL character string: p[0] is the length, so p[0]+1 bytes are copied
 * including the length byte itself. */
/* These two do not yet reproduce their bytes -- see the note below -- so they
 * are not registered as units, and the build supplies their addresses as
 * absolutes instead. Round 545 gives them public source linkage; the canonical
 * comparison adapter handles its unselected definitions separately.
 *
 * The whole difference, 11 bytes each, is one fold: the firmware loads
 * &appBasicAttrs and adds the field offset, this build folds symbol+offset into
 * a single pool constant. Both pool words in the firmware hold the same base,
 * which is what makes the intent unmistakable. Tried and rejected: a pointer to
 * the struct in a local, a u8 base with an index, and a volatile pointer (which
 * makes it far worse). The addend form is what the assembler prefers and it is
 * not reachable from the source.
 *
 * Round 280 swept it: every flag in flagsweep's corpus leaves the distance at
 * four, and the one hypothesis the earlier rounds had not tried --
 * -fsection-anchors, which makes GCC load a block base and add member offsets,
 * exactly the shape the image has -- changes nothing here, because
 * appBasicAttrs is extern in this tree and anchors only apply to objects whose
 * section GCC knows. -fno-merge-constants, -fno-gcse and -fno-common are also
 * inert. Closed unless the data block is ever defined in this translation unit,
 * which would be the only way to test the anchor idea properly.
 *
 * Remaining difference is compiler-only (round 590), for both setters: the
 * field address as a base load plus `adds #4'/`#28' in the image and one
 * folded pool word here, the same address. */
void app_setManufacturerName(u8 *p)
{
	memcpy(appBasicAttrs.manuName, p, p[0] + 1);
}

/* Copy a ZCL string (length byte first) into the Basic cluster's model id. */
void app_setModelId(u8 *p)
{
	memcpy(appBasicAttrs.modelId, p, p[0] + 1);
}

void app_setRmsVoltage(u16 v)
{
	appElecAttrs.rmsVoltage = v;
}

void app_setRmsCurrent(u16 v)
{
	appElecAttrs.rmsCurrent = v;
}

void app_setActivePower(u16 v)
{
	appElecAttrs.activePower = v;
}

/*
 * app_setManufacturerName and app_setModelId are 11 bytes off each, and this is
 * now recorded as settled rather than open. The firmware loads the block base
 * and adds the member offset:
 *
 *     ldr r0, =appBasicAttrs ; adds r0, #4 ; bl memcpy
 *
 * where this build folds base+4 into a single pool word. Same address, same
 * call, same everything else. Tried across four rounds and none of it moved the
 * form: struct member, explicit pointer arithmetic, a cast on the base, a
 * separate array symbol, and declaring the object with and without an alignment
 * attribute. Whether a symbol-plus-constant is folded into the literal or built
 * with an ADD is a decision inside the compiler that the source does not appear
 * to reach, so this is the compiler-induced class the goal permits.
 */
