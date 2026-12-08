/*
 * nv_reset.c -- clearing the application's NV modules.
 *
 * 0x10b34. Modules 3 through 7, skipping 4.
 *
 * Four is NV_MODULE_NWK_FRAME_COUNT, and leaving it alone is required rather
 * than incidental: the outgoing frame counter must never go backwards, or the
 * network will reject this device's frames as replays until its own counter
 * catches up. Everything else in the range is application state that a reset is
 * meant to discard.
 *
 * Note the range does not start at zero: modules 0 to 2 -- ZB_INFO, the address
 * table and APS -- are the stack's own and are left alone here. A factory reset
 * (nv_resetToFactoryNew) clears those as well as these, and also skips only
 * module 4. Neither touches the firmware's own modules above 7, such as the
 * meter calibration in module 9.
 *
 * BYTE-EXACT since round 581 (44 bytes, was a 28-byte near miss). The note
 * above the function has the history.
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
#include "nv_reset.h"
#include "sdk_drv_nv.h"   /* nv_resetModule, nv_sts_t */

#define NV_MODULE_FIRST_APP          3
#define NV_MODULE_NWK_FRAME_COUNT    4
#define NV_MODULE_LAST_APP           7


/*
 * BYTE-EXACT since round 581. Two things were wrong, and neither was the
 * loop. This unit declared nv_resetModule returning void, where drv_nv.h:390
 * says nv_sts_t: with the real return type GCC no longer peels the loop away,
 * and keeps the image's rotated loop with its second induction variable. And
 * the counter is a full word, not a u8 -- a byte counter makes GCC re-narrow
 * it every pass. Both came out of round 581, when the private prototype was
 * replaced by the SDK one. What follows is the analysis from when this was a
 * 28-byte near miss, kept because it explains the image's loop shape.
 *
 * WAS: NEAR MISS, 28 bytes against the image's 44, and this build was the more
 * optimised of the two. Both call nv_resetModule with 3, 5, 6 and 7, in that
 * order, and nothing else.
 *
 * GCC unrolls the loop completely, propagates the constants and emits four
 * straight calls, with the `i != NV_MODULE_NWK_FRAME_COUNT' test folded away
 * because it is decidable for every iteration:
 *
 *     nv_resetModule(3); nv_resetModule(5); nv_resetModule(6); nv_resetModule(7);
 *
 * The image keeps ONE real loop. It copies the first skip test and call ahead
 * of it (0x10b3a-0x10b42) -- loop rotation, which is why the body appears twice
 * -- and carries a second induction variable, i+1 in r5 beside i in r4, which
 * it tests against 7 to decide whether to go round again (`tcmp r5, #7' at
 * 0x10b46 and 0x10b5a). The skip is a branch back to the increment
 * (0x10b50 -> 0x10b4a), which is why the disassembly has a jump target inside
 * its own loop. It is not unrolled: each pass makes at most one call.
 *
 * The transformation has a knob and the knob does not reach it (round 167).
 * With `--param max-completely-peel-times' at 4 or below the loop survives but
 * costs 52 bytes; at 8 or above it is peeled away again to 28. There is no value
 * that produces 44. A do-while, a post-increment condition and an int counter
 * all give the same 28. `--param max-completely-peel-times=0' loses no existing
 * match across all 86 placed sources, but it was not adopted: it does not fix
 * this function either, and adopting a flag asserts something about the
 * original build.
 *
 * The parameter is u8 rather than s8 on the evidence of the call: the firmware
 * narrows the argument with a *logical* shift right, which is what a conversion
 * to an unsigned type emits. It changes no bytes here -- the values 3 to 7 are
 * constants and get folded -- but it is what the firmware says the type is.
 *
 * `shape.py' reports ten instructions here against the image's twenty, the
 * largest imbalance in the tree; as with app_scheduleBuildReport (round 206),
 * an imbalance in the image's favour means the vendor's compiler did less, not
 * that this reconstruction does less.
 */
void nv_resetAppModules(void)
{
	u32 i;

	for(i = NV_MODULE_FIRST_APP; i <= NV_MODULE_LAST_APP; i++){
		if(i != NV_MODULE_NWK_FRAME_COUNT){
			nv_resetModule(i);
		}
	}
}
