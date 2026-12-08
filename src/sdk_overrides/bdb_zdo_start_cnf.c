/*
 * bdb_zdo_start_cnf.c -- the ZDO start-device confirmation arriving back at BDB.
 *
 * 0xdec0, 416 bytes. A five-way jump table on g_bdbCtx.state, with the table at
 * 0x2d124; any state above four returns without doing anything. Every case
 * splits on the confirmation's status, and all the failure paths converge on
 * two shared tails that record a commissioning status and wake the BDB task.
 *
 * Three of the five states are certain. State 0 is BDB_STATE_IDLE, already
 * established by bdb_topLevelCommissioning, and a start confirmation arriving
 * while BDB is idle is the stack having started by itself at power-up rather
 * than because anything asked it to -- which is why that case is the one that
 * checks whether the stored commissioning information is still accurate. State
 * 1 records initResult and nothing else, so it is initialisation. State 2 hands
 * the confirmation to zcl_touchLinkDevStartIndicate either way, so it is
 * touchlink.
 *
 * States 3 and 4 are named for what their cases do, not from an SDK
 * enumeration: one schedules the next commissioning step on a timer, the other
 * reports completion to the application callback. The numbers are the
 * firmware's and the mapping to Telink's enum has not been checked against a
 * header.
 *
 * The commissioning-status and event values are in the same position: the
 * numbers are certain, the SDK's names for them are not, so each constant is
 * defined here with the path that produces it.
 *
 * 412 bytes against 416, 345 differing (it was parked at 428 until the two
 * changes listed above the function brought it under). The dispatch is exact
 * -- the bounds test, the shift, the table load and the jump are byte for byte
 * the firmware's -- and the difference is entirely in how the five case bodies
 * are laid out. The firmware emits them in the order 4, 3, 0, 1, 2; this build
 * emits them in a different order and the addresses diverge from the first body
 * onwards.
 *
 * Writing the cases in the firmware's order does not help. It was tried, and
 * the bodies did not move: the layout stayed exactly as it was and the function
 * grew eight bytes. So for a switch compiled to a jump table, GCC's body
 * placement follows neither the source order nor the table order, which is the
 * counterpart to round 150's finding that its *dispatch* order ignores the
 * source too. An if/else-if chain is the only construct so far whose order the
 * compiler honours.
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
#include "zb_storage.h"   /* g_invalid_addr */
#include "zb_task_queue.h"   /* tl_zbTaskPost */
#include "sdk_bdb.h"
#include "sdk_ev_timer.h"
#include "sdk_ss.h"
#include "sdk_string.h"
#include "sdk_zcl_zll.h"
#include "nwk_ctx.h"
#include "bdb_types.h"
#include "bdb_task_post.h"
#include "bdb_zdo_start_cnf.h"
#include "ss_info_base.h"
extern zb_info_t g_zbInfo __attribute__((aligned(4)));	/* alignment view: this unit sees it 4-aligned */
extern bdb_ctx_t g_bdbCtx __attribute__((aligned(4)));   /* alignment view: this unit sees it 4-aligned */
extern ss_info_base_t ss_ib __attribute__((aligned(4)));   /* alignment view: this unit sees it 4-aligned */

/*
 * States this confirmation is dispatched on. BDB_STATE_IDLE comes from
 * bdb_types.h; the rest are local because their names are inferences from this
 * function and should not spread until something else corroborates them.
 */
#define BDB_STATE_INIT                 1
#define BDB_STATE_TOUCHLINK            2
#define BDB_STATE_START_CONTINUE       3   /* success schedules the next step  */
#define BDB_STATE_START_COMPLETE       4   /* success reports to the app       */

/*
 * Commissioning statuses written into g_bdbCtx.status, by the path that writes
 * them. BDB_COMMISSION_STA_SUCCESS (0), and _NO_NETWORK (3), written when state
 * 3 confirmed a failure, are in bdb_types.h.
 */
#define BDB_COMMISSION_STA_TARGET_FAILURE  5   /* state 4 confirmed a failure  */
#define BDB_COMMISSION_STA_PARENT_LOST    13   /* idle, network lost (0x60)    */
#define BDB_COMMISSION_STA_REJOIN_FAILURE 14   /* idle, any other failure      */

/*
 * Events posted to bdb_task. Only the numbers are established; each is named
 * for the situation that posts it.
 */
#define BDB_EVT_INIT_DONE              1
#define BDB_EVT_STARTED                7
#define BDB_EVT_COMPLETE_OK            8
#define BDB_EVT_COMPLETE_FAIL          9

/*
 * The two events state 3 can schedule, 200 ms later, through the trampoline.
 * Which one depends on whether a trust centre is known and on the stored
 * link-key state, so they are consecutive by construction rather than by
 * meaning.
 */
#define BDB_EVT_START_NEXT_BASE        5

/*
 * zdo_api.h's ZDO_NETWORK_LOST, the status the network layer reports when an
 * orphan scan finds no parent (zdo_nwk_manager.c defines it under that name;
 * the prefix here keeps the macro this file's own). It is the one failure the
 * idle case distinguishes: the SDK's bdb.c maps it to PARENT_LOST and any
 * other failure to REJOIN_FAILURE. (Until round 586 this file called it
 * REJOIN_REFUSED and had the two status names swapped; the values were right.)
 */
#define BDB_ZDO_NETWORK_LOST           0x60

/* The event value before a case assigns one. */
#define BDB_EVT_IDLE                   0

/* Passed to the application's commissioning callback on a completed start. */
#define BDB_COMMISSION_CB_STA_STARTED  15

/* Delays, in milliseconds. */
#define BDB_START_NEXT_STEP_DELAY_MS   200
#define BDB_TOUCHLINK_INDICATE_DELAY_MS 400

/* zdo_api.h:119, the start-device confirm; only its status, +0, is read here. */
#include "ss_zdo_types.h"


/*
 * Round 460 replaced this file's two-byte view of the network context with the
 * shared model in src/nwk_ctx.h, and the two bytes turn out to be **one bit
 * each of the vendor's two flag bytes**. Setting 0x80 at +49 is bit 7, which
 * nwk_ctx.h:119 calls `joinAccept'; testing 0x80 at +50 is bit 7 of the next
 * byte, which it calls `parentIsChanged' -- "a flag indicates that the
 * device's parent is changed through rejoin". That is exactly the condition
 * this function tests before deciding the saved commissioning information no
 * longer describes the network, so the vendor's name says **why** the test is
 * there where the invented one only said what it was for.
 */

/*
 * ss_ib is ss_info_base.h's complete model. This file carried a 64-byte prefix
 * of it, ss_ib_t, until round 582 -- the same offsets, and since round 229 the
 * vendor's field names (security_service.h:145): the 3-bit field at +62 is
 * `securityLevel' and the 2-bit field beside it `activeSecureMaterialIndex'.
 * The bitfields are bitfields rather than shifts because the firmware extracts
 * them exactly as a 3-bit and a 2-bit field would be.
 */

extern nwk_ctx_t g_zbNwkCtx __attribute__((aligned(4)));	/* alignment view: this unit sees it 4-aligned */


/*
 * WHAT THIS IS, AND WHERE IT STANDS.
 *
 * The confirmation the ZDO gives back when a start attempt finishes. What it
 * means depends entirely on why the start was attempted, which is why the whole
 * body is a switch on the commissioning state -- five states, five completely
 * different notions of "started".
 *
 * All five case bodies were verified against the image instruction by
 * instruction in round 241, using the switch's own jump table (a pool word at
 * 0xe038 points at the table in flash at 0x2d124, so the table is one level of
 * indirection further out than it looks) to map each case number to its body.
 * The semantics below are the image's; the byte layout is not.
 *
 * ROUND 586: written in the SDK's own shape (bdb.c's bdb_zdoStartDevCnf: a
 * `state' local, `evt' assigned before each post, every case an if/else on
 * SUCCESS, INIT storing SUCCESS and then FAILURE) and the five case bodies
 * come out in the image's order, 4, 3, 0, 1, 2 -- which round 241 had
 * concluded no source form reaches. 345 -> 65 bytes differing; the 420 here
 * against the image's 416 is the shared `bx r3' stub after the pool, not
 * code. One hint, unlikely() on the touchlink success, lays that arm out of
 * line as the image has it (65 differing).
 *
 * BYTE-EXACT (round 587). The order of the four cold blocks at the end
 * (image: touchlink success, START_CONTINUE failure, the idle 0x60 arm, the
 * parentIsChanged test) is the block placer's, and a greedy search over
 * likely()/unlikely() on every condition and operand found the combination
 * that gives it: unlikely() on the touchlink success (65), likely() on the
 * channel-moved operand of the idle save test (52), likely() on the
 * START_CONTINUE success (45), unlikely() on the 0x60 network-lost test (0).
 * Each hint alone was measured before (round 586) and none of them is the
 * image's order on its own; together they are.
 *
 * The earlier version posted IDLE's event once after a conditional status
 * and stored initResult once from the comparison; the SDK shape does
 * neither, and the image follows the SDK.
 */
void bdb_zdoStartDevCnf(zdo_startDevCnf_t *pStartDevCnf)
{
	u32 evt = BDB_EVT_IDLE;
	u8 state = g_bdbCtx.state;

	switch(state){
	case BDB_STATE_IDLE:
		/*
		 * Nothing asked for this: a rejoin the stack ran on its own. If the
		 * key type or the channel has moved since the commissioning
		 * information was written, or something has already marked it
		 * stale, it is saved again before the task is told.
		 */
		if(pStartDevCnf->status == BDB_COMMISSION_STA_SUCCESS){
			g_bdbAttrs.nodeIsOnANetwork = 1;
			g_zbNwkCtx.joinAccept = 1;
			g_bdbCtx.status = BDB_COMMISSION_STA_SUCCESS;

			/* likely()/unlikely() here and below: the image's block
			 * order for the four cold arms, see the header. */
			if(zdo_ssInfoKeyGet() != ss_ib.activeSecureMaterialIndex ||
			   likely(g_zbInfo.macPib.phyChannelCur != g_bdbCtx.channel) ||
			   g_zbNwkCtx.parentIsChanged){
				g_zbNwkCtx.parentIsChanged = 0;
				tl_zbTaskPost(bdb_commissioningInfoSave, (void *)0);
			}
		}else{
			if(unlikely(pStartDevCnf->status == BDB_ZDO_NETWORK_LOST)){
				g_bdbCtx.status = BDB_COMMISSION_STA_PARENT_LOST;
			}else{
				g_bdbCtx.status = BDB_COMMISSION_STA_REJOIN_FAILURE;
			}
		}
		evt = BDB_EVT_STARTED;
		tl_zbTaskPost(bdb_task, (void *)evt);
		break;

	case BDB_STATE_INIT:
		evt = BDB_EVT_INIT_DONE;
		/* BDB_INIT_STATUS_SUCCESS (0), then _FAILURE (1) on a failed start */
		g_bdbCtx.initResult = 0;
		if(pStartDevCnf->status != BDB_COMMISSION_STA_SUCCESS){
			g_bdbCtx.initResult = 1;
		}
		tl_zbTaskPost(bdb_task, (void *)evt);
		break;

	case BDB_STATE_TOUCHLINK:
		/* unlikely(): the image lays the success arm out of line */
		if(unlikely(pStartDevCnf->status == BDB_COMMISSION_STA_SUCCESS)){
			g_bdbAttrs.nodeIsOnANetwork = 1;
			g_zbNwkCtx.joinAccept = 1;
			ev_timer_taskPost(zcl_touchLinkDevStartIndicate,
			                  (void *)(u32)pStartDevCnf->status,
			                  BDB_TOUCHLINK_INDICATE_DELAY_MS);
		}else{
			zcl_touchLinkDevStartIndicate((void *)(u32)pStartDevCnf->status);
		}
		break;

	case BDB_STATE_START_CONTINUE:
		if(likely(pStartDevCnf->status == BDB_COMMISSION_STA_SUCCESS)){
			g_bdbAttrs.nodeIsOnANetwork = 1;
			g_bdbCtx.status = BDB_COMMISSION_STA_SUCCESS;

			/*
			 * With a trust centre known and security on, the next step
			 * is the link-key one; otherwise the plain next step.
			 */
			if(memcmp(ss_ib.trust_center_address, g_invalid_addr, 8) != 0
			   && ss_ib.securityLevel){
				evt = BDB_EVT_START_NEXT_BASE + 1;
			}else{
				evt = BDB_EVT_START_NEXT_BASE;
			}
			ev_timer_taskPost(bdb_taskPostTimerCb, (void *)evt,
			                  BDB_START_NEXT_STEP_DELAY_MS);
		}else{
			g_bdbCtx.status = BDB_COMMISSION_STA_NO_NETWORK;
			evt = BDB_EVT_STARTED;
			tl_zbTaskPost(bdb_task, (void *)evt);
		}
		break;

	case BDB_STATE_START_COMPLETE:
		if(pStartDevCnf->status == BDB_COMMISSION_STA_SUCCESS){
			g_bdbAttrs.nodeIsOnANetwork = 1;
			g_zbNwkCtx.joinAccept = 1;
			g_bdbCtx.status = BDB_COMMISSION_STA_SUCCESS;
			evt = BDB_EVT_COMPLETE_OK;

			/* The callback pointer is re-read for the call, as the SDK
			 * spells it (g_bdbCtx.bdbAppCb->...). */
			if(((bdb_appCb_t *)g_bdbCtx.bdbAppCb)->bdbCommissioningCb){
				((bdb_appCb_t *)g_bdbCtx.bdbAppCb)->bdbCommissioningCb(
				        BDB_COMMISSION_CB_STA_STARTED, 0);
			}
		}else{
			g_bdbCtx.status = BDB_COMMISSION_STA_TARGET_FAILURE;
			evt = BDB_EVT_COMPLETE_FAIL;
		}
		tl_zbTaskPost(bdb_task, (void *)evt);
		break;

	default:
		break;
	}
}
