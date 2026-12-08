/*
 * bdb_commissioning_ctx.c -- the BDB commissioning gate, and the find-and-bind
 * cluster list.
 *
 * Both are Telink's, reconstructed from zigbee/bdb/bdb.c.
 *
 * bdb_topLevelCommissioning is the single gate every commissioning method goes
 * through: it refuses if a procedure is already running, records the role, and
 * posts the start event to the BDB task rather than doing any work itself.
 *
 * Redundant, and kept deliberately. Round 84 found that compiling the SDK's own
 * zigbee/bdb/bdb.c reproduces these functions byte for byte, so this file is a
 * transcription of code the toolchain can already build from Telink's source.
 * It stays only because bdb.c cannot be registered as a unit: its matching
 * functions call static siblings that still differ, and a placed object must
 * bring its whole static call graph. If those siblings are ever matched, the
 * right move is to register these three from bdb.c and delete this file.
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
#include "zb_task_queue.h"   /* tl_zbTaskPost */
#include "sdk_bdb.h"
#include "bdb_types.h"
#include "bdb_commissioning_ctx.h"
#include "bdb_commission.h"
extern zb_info_t g_zbInfo __attribute__((aligned(4)));	/* alignment view: this unit sees it 4-aligned */
extern bdb_ctx_t g_bdbCtx __attribute__((aligned(4)));   /* alignment view: this unit sees it 4-aligned */


/*
 * Refuses unless BDB is idle and no commissioning is already in progress. The
 * two conditions are separate -- state is the task's, commissioningStatus is
 * the attribute the coordinator can read -- and either one being busy is
 * enough to turn the request away.
 *
 * The parameter is a full word, not a u8. Declared `u8 target', GCC narrows the
 * incoming argument with `lsl #24; lsr #24' where the firmware simply moves it,
 * which cost two bytes and put the function over its slot. Widening the
 * parameter removed the narrowing and the size is now right.
 *
 * Parked at 42 of 60 on register allocation, and the shape of it is plain: the
 * firmware copies the argument into r4 and keeps r0 holding the busy return
 * value from before the first test, so both exits already have it in place.
 * This build keeps the argument in r0 and materialises the result in r3, which
 * costs a move at the end. Restructuring to a single exit with a status
 * variable -- the change that fixed the instruction counts in
 * zcl_tuya_cmdHandler -- makes no difference here. Round 585 added the SDK's
 * own shape inverted (the work under `idle && !in-progress', busy returned
 * last), the two busy tests as separate returns, and the role taken into a
 * local first: all still 42. (The SDK's function is static and takes a u8.)
 *
 * Round 586: unlikely() on the busy test is still 42; likely() is 59. Round 587:
 * every likely/unlikely placement on the test and on each of its two operands
 * (27 combinations, exhaustive) is 42 or worse.
 *
 * Round 589, the cause: LINKAGE, a unit-level effect. Compiled exactly as the
 * SDK declares it -- `static u8 bdb_topLevelCommissioning(u8 target)', this
 * body unchanged, with callers in the same file -- it is BYTE-EXACT (probe:
 * the header prototype renamed away, a noinline static, a two-call wrapper
 * standing in for bdb.c's callers). GCC trusts a local function's byte
 * argument to be extended already, as round 587 found for the zdp clone, and
 * the allocation the image shows (argument to r4, the busy value in r0
 * before the first test) follows. Here the callers live in
 * bdb_commissioning_start.c, so the function has to be global and cannot get
 * that treatment; it becomes exact when the vendor's bdb.o is rebuilt as one
 * unit with its callers. Not restructured here.
 * Remaining difference is compiler-only (round 590): register-only: the same
 * calls, data accesses, constants and decisions; only registers, scheduling or
 * block order differ.
 */
u8 bdb_topLevelCommissioning(u32 target)
{
	u32 evt;

	if(BDB_STATE_GET() != BDB_STATE_IDLE ||
	   g_bdbAttrs.commissioningStatus == BDB_COMMISSION_STA_IN_PROGRESS){
		return BDB_STATE_COMMISSIONING_BUSY;
	}

	g_bdbCtx.role = target;
	g_bdbAttrs.commissioningStatus = BDB_COMMISSION_STA_IN_PROGRESS;

	evt = BDB_EVT_COMMISSIONING_START;
	tl_zbTaskPost(bdb_task, (void *)evt);

	return BDB_STATE_IDLE;
}

/* Records what an initiator should look for during finding and binding. */
void bdb_findBindMatchClusterSet(u8 clusterNum, u16 clusterId[])
{
	g_bdbCtx.clusterNum = clusterNum;
	g_bdbCtx.clusterList = clusterId;
}
