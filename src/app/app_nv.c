/*
 * app_nv.c -- the plug's persistent state, and the two halves that move it.
 *
 * One 8-byte record in NV module 3 (the ZCL module), item 0x21, holds everything
 * the plug has to remember across a power cycle: how much energy it has
 * measured, whether it was on, what it should do when mains returns, and two
 * manufacturer settings. The layout is not guessed -- the save and the load were
 * read independently, from opposite directions, and agree field for field.
 *
 * The save reads the stored record first and refreshes differing fields, then
 * writes even when the record already matches. A missing item is created;
 * other read errors return without writing. The caller ignores write status.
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
#include "sdk_drv_nv.h"
#include "app_attributes.h"
#include "app_persistence.h"

#define NV_ITEM_APP_STATE   0x21
#define NV_APP_RECORD_LEN   8

/* The record as it sits in flash. The byte order is the firmware's own: the
 * summation occupies 0..3 and the four On/Off bytes are not in attribute order,
 * which is why they are named individually rather than as a struct copy. */
#define REC_SUMMATION       0    /* u32, low word of CurrentSummationDelivered */
#define REC_MFG_8000        4
#define REC_ONOFF           5
#define REC_MFG_8001        6
#define REC_STARTUP_ONOFF   7

extern appOnOffAttrs_t appOnOffAttrs __attribute__((aligned(4)));

/*
 * The metering total read through a byte-aligned view. -fpack-struct makes
 * this one-member struct alignment 1, so GCC loads the four bytes and ORs
 * them in its own order -- the image's -- rather than a hand-written one.
 */
typedef struct {
	u32 v;
} nvU32Unaligned_t;

#define SUMMATION_UNALIGNED 	(((const nvU32Unaligned_t *)&zclMetering_current_summation_deliverd)->v)

/*
 * Copy the current values into the record. Both arms of appAttrsSaveToNv
 * expand it: the refresh of a record that differs and the fill of a missing
 * one.
 */
#define REC_FILL(rec)	do{	\
	(rec).b[REC_ONOFF]         = appOnOffAttrs.onOff;	\
	(rec).b[REC_STARTUP_ONOFF] = appOnOffAttrs.startUpOnOff;	\
	(rec).b[REC_MFG_8001]      = appOnOffAttrs.indicatorMode;	\
	(rec).b[REC_MFG_8000]      = appOnOffAttrs.childLock;	\
	(rec).sum = SUMMATION_UNALIGNED;	\
}while(0)

/*
 * Restore the 8-byte record (NV module ZCL, item 0x21) into the attributes:
 * the metering total's low word, OnOff, StartUpOnOff and the two
 * manufacturer attributes. If the read fails nothing is changed.
 */
void appAttrsLoadFromNv(void)
{
	u8 rec[NV_APP_RECORD_LEN];

	if(nv_flashReadNew(1, NV_MODULE_ZCL, NV_ITEM_APP_STATE,
	                   NV_APP_RECORD_LEN, rec) != NV_SUCC){
		return;
	}

	((u8 *)&zclMetering_current_summation_deliverd)[0] = rec[REC_SUMMATION + 0];
	((u8 *)&zclMetering_current_summation_deliverd)[1] = rec[REC_SUMMATION + 1];
	((u8 *)&zclMetering_current_summation_deliverd)[2] = rec[REC_SUMMATION + 2];
	((u8 *)&zclMetering_current_summation_deliverd)[3] = rec[REC_SUMMATION + 3];

	appOnOffAttrs.onOff        = rec[REC_ONOFF];
	appOnOffAttrs.startUpOnOff = rec[REC_STARTUP_ONOFF];
	appOnOffAttrs.indicatorMode  = rec[REC_MFG_8001];
	appOnOffAttrs.childLock  = rec[REC_MFG_8000];
}

/*
 * Always writes. The comparison chain decides only whether the buffer just read
 * back from NV needs its fields refreshed before the write -- when every field
 * already matches, the firmware jumps past the stores straight to the write
 * (0x11f3e -> 0x11eac) and puts the identical record back.
 *
 * That is worth stating plainly because it is the opposite of what this looked
 * like at first. Telink's NV is log-structured: every write appends a new item
 * rather than overwriting one, so a redundant write still consumes space and
 * still brings the sector rollover closer. Combined with the energy total
 * stepping every few seconds under load, this is a steady stream of NV writes,
 * which is the traffic that eventually reaches the allocator bug the repair
 * patch fixes. The 200 ms coalescing timer is the only thing throttling it.
 */
/*
 * 133 bytes off and shorter than the original, which is the byte-wise reads:
 * the firmware forms the summation with ldrb/shift/orr at each of three sites,
 * where app_energyAccumulate word-accesses the same variable. Declaring a byte
 * view here does produce those loads but overshoots to 292 bytes -- the
 * surrounding compare chain expands with it. Neither spelling is right yet, so
 * the shorter and clearer one is committed and left unregistered.
 *
 * Round 72 measured it properly. Both sides are 172 bytes and 84 instructions,
 * so nothing is missing -- but they spend those instructions differently. The
 * firmware pays 11 instructions at each of three sites to build the summation
 * from bytes and has a *shorter* comparison chain; this build pays 2 per site
 * and a longer one. Building the value from four byte reads at all three sites,
 * exactly as appAttrsLoadFromNv does in the other direction, gives 328 bytes --
 * so the byte reads are right but the compare chain that surrounds them is not,
 * and changing one without the other makes it worse.
 *
 * Round 73 read the firmware's chain instruction by instruction. The comparison
 * order is exactly the one below -- onOff, startUpOnOff, indicatorMode,
 * childLock, summation -- and the attribute offsets it reads are 8, 4, 6 and
 * 7, which is an independent confirmation of appOnOffAttrs_t. So the source
 * shape here is right.
 *
 * What the firmware does that this build does not is *share*: each comparison's
 * not-equal branch jumps into the middle of the refresh block at the point
 * where the registers it needs are already loaded, so the chain and the refresh
 * are one piece of code rather than two. That is GCC's tail-merging, and round
 * 59 already established it is not reachable from the source -- there the
 * problem was the mirror image, this build merging where the firmware did not.
 *
 * Both sides are 172 bytes and 84 instructions. This build spends about 27 of
 * them on an unshared chain; the firmware spends about 27 on byte-building the
 * summation three times. The totals happen to match. The source is
 * behaviourally correct and stays unregistered.
 */
/*
 * THE METERING TOTAL IS READ A BYTE AT A TIME, and that is the whole point of
 * this function's shape.
 *
 * Until round 204 this read it with `*(u32 *)&...', which is the obvious
 * spelling and produced a function of 172 bytes against the image's 228 -- 56
 * bytes *short*, which should have been suspicious on its own. The image loads
 * the global's four bytes separately and ORs them together, then stores the
 * assembled value into the stack record as a single word.
 *
 * Both halves of that are explained by what each object is. The attribute lives
 * in a packed ZCL structure, so nothing guarantees its alignment and the
 * compiler that built this firmware could not assume any; the record is a local
 * array, whose alignment the compiler does know. The firmware is not being
 * careful for its own sake -- it simply had no choice about one and every
 * choice about the other.
 *
 * appAttrsLoadFromNv below already writes that global byte by byte, established
 * several rounds earlier. The two now agree, which they did not before.
 *
 * Twelve bytes over the image, and the excess is register allocation: `pSum'
 * stays live across the nv_flashReadNew call here and costs a callee-saved
 * register. Four spellings were measured --
 *
 *     *(u32 *)&global (was here)      172 bytes, structurally wrong
 *     byte compare and byte store     248 bytes, an || chain per byte
 *     pSum at function scope          240 bytes   <- kept
 *     pSum scoped to each branch      244 bytes
 *     a macro, no pointer at all      292 bytes, address rematerialised 12 times
 *     a static inline helper          292 bytes, inlined to the same thing
 *
 * -- and the kept one is the only one that both reads the global bytewise and
 * writes the record as a word. It is not the smallest differing count; it is
 * the one that models the firmware correctly, which matters more.
 *
 * Round 205 diffed the refresh block and found it now matches the image
 * instruction for instruction. What is left is exactly the hoisting: the image
 * materialises the global's address **once per block** with its own
 * pc-relative load, where this build either keeps it in a callee-saved register
 * for the whole function (240) or reloads it for every byte (292). No spelling
 * tried lands in between, and C has no way to ask for one. That is register
 * allocation, and it is where this function stops.
 *
 * ROUND 586: 231 -> 2, and the image's 228 bytes. It stops being register
 * allocation once the read is not hand-assembled: through an alignment-1 view
 * of the attribute (nvU32Unaligned_t) GCC expands the unaligned load itself,
 * in the image's byte order, with the address loaded once per block -- the
 * "in between" no spelling above reached. The total is also the first operand
 * of the compare, for the image's operand order. Left: the refresh arm stores
 * the word through `sp, #4' in the image and through r4 (= &rec) here.
 * Measured, all 2: the store as ((u32 *)rec)[0] or through a u32 pointer
 * local; the summation stored first is 7, and through memcpy 155. Round 587:
 * all sixteen pairings of `*(u32 *)&rec[0]', `*(u32 *)rec', `((u32 *)rec)[0]'
 * and `*(u32 *)(rec + 0)' across the two arms are 2.
 *
 * BYTE-EXACT (round 589). The record is a union of the byte array and the
 * u32 total (REC_SUMMATION is 0, so the word member is that field): a store
 * to a member of a local object is addressed off the frame, `sp, #4', where a
 * store through a cast of the array's address goes through the pointer
 * register. Any one of the three word accesses through the member is enough
 * (the other two through `*(u32 *)&rec.b[0]'); the union with all three as
 * casts is still 2. A u32[2] array with a u8 pointer view is 307 bytes off.
 */
void appAttrsSaveToNv(void)
{
	/* The record as bytes and, at REC_SUMMATION (0), as the u32 total. */
	union { u8 b[NV_APP_RECORD_LEN]; u32 sum; } rec;
	u8 st;

	st = nv_flashReadNew(1, NV_MODULE_ZCL, NV_ITEM_APP_STATE,
	                     NV_APP_RECORD_LEN, rec.b);
	if(st == NV_SUCC){
		if(rec.b[REC_ONOFF] != appOnOffAttrs.onOff ||
		   rec.b[REC_STARTUP_ONOFF] != appOnOffAttrs.startUpOnOff ||
		   rec.b[REC_MFG_8001] != appOnOffAttrs.indicatorMode ||
		   rec.b[REC_MFG_8000] != appOnOffAttrs.childLock ||
		   SUMMATION_UNALIGNED != rec.sum){
			REC_FILL(rec);
		}
	}else if(st == NV_ITEM_NOT_FOUND){
		REC_FILL(rec);
	}else{
		return;
	}

	nv_flashWriteNew(1, NV_MODULE_ZCL, NV_ITEM_APP_STATE,
	                 NV_APP_RECORD_LEN, rec.b);
}
