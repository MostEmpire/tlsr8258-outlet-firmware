/*
 * app_bdb.c -- the application's BDB callbacks.
 *
 * user_init passes bdb_init a bdb_appCb_t at appBdbAppCb, whose first four slots are
 * app_bdbInitCb, app_bdbCommissioningCb, app_bdbIdentifyCb and
 * app_bdbFindBindSuccessCb. None of them do anything themselves; they translate
 * BDB events into calls on appNwkHooks, the 32-byte block app_nwkHooksSet
 * installs.
 *
 * Seven of the eight hook slots have been placed by finding the code that reads
 * them. The eighth is unused in this firmware; app_nwk_hooks.h records that fact.
 *
 * Round 213 audited that eighth slot properly, because "nothing found that
 * reads it" is an absence of evidence and this project has already been caught
 * once believing one -- round 212 found a comment in rf_cca.c (now lib/mac_phy.c) claiming the CCA
 * sample log was never read, when the reader simply had no name yet.
 *
 * This one holds up, and holds up more strongly than it was written. There are
 * exactly six references to appNwkHooks anywhere in the image, all of them pool
 * words in the 0x13ae8..0x13ca4 range, and none of the code around them loads
 * offset 24. Nothing references appNwkHooks+24 as a constant either. And the
 * only writer -- app_nwkHooksInstall, which builds the block on the stack and
 * hands it to app_nwkHooksSet -- stores **zero** there, alongside the two named
 * slots this application also leaves empty.
 *
 * So the slot is not merely unexplained: in this firmware it is written NULL
 * once and never loaded. It is a hole in the vendor's hook table that this
 * product does not use, so it is named unusedCallback without assigning an unsupported role.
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
#include "sdk_drv_hw.h"
#include "app_bdb.h"
#include "app_nwk.h"
#include "app_user_timers.h"
#include "app_runtime.h"

#include "app_nwk_hooks.h"
#include "zb_api_fns.h"
#include "nv_reset.h"
#include "mac.h"
#include "bdb_types.h"
#include "nwk_nlme_types.h"   /* NLME_REJOIN_METHOD_REJOIN */

extern appNwkHooks_t appNwkHooks __attribute__((aligned(4))); /* alignment view: this unit sees it 4-aligned */

/* bdb.h */
#define BDB_INIT_STATUS_SUCCESS               0

#define BDB_COMMISSION_STA_TCLK_EX_FAILURE   10
#define BDB_COMMISSION_STA_FORMATION_DONE    13


/*
 * Reported once, when the stack has finished starting up. Anything other than
 * success is ignored; otherwise the application is told which of the two
 * situations it woke in.
 *
 * Written with the joined case first so that the unjoined call stays inline,
 * which is how the firmware lays it out.
 */
void app_bdbInitCb(u8 status, u8 joinedNetwork)
{
	if(status != BDB_INIT_STATUS_SUCCESS){
		return;
	}

	if(joinedNetwork != 0){
		if(appNwkHooks.onStartJoined){
			appNwkHooks.onStartJoined();
		}
	}else{
		if(appNwkHooks.onStartUnjoined){
			appNwkHooks.onStartUnjoined();
		}
	}
}

/* Stop the network action's bounding timer and release its user timer slot. */
void app_retryTimerStop(void)
{
	app_userTimerStop(appRetryTimerSlot);
	appRetryTimerSlot = APP_TIMER_SLOT_NONE;
}

/*
 * Every outcome BDB reports. Three of them are acted on.
 *
 * Success stops the retry that was waiting on this and clears the application
 * half of NV -- modules ZCL upward, so the schedules, OTA state, application
 * data and stored keys all go, while the stack's own three and the frame
 * counter are left alone. Joining a network is treated as starting over.
 *
 * No network, and a trust-centre key exchange that failed, are both "did not
 * get on" and go the same way: tell the application, then try again.
 *
 * Formation done is the coordinator-side outcome, and it is followed by a
 * rejoin on the channel mask the APS layer settled on.
 */
void app_bdbCommissioningCb(u8 status, void *arg)
{
	/* An if/else-if chain, not a switch. Written as a switch, GCC builds a
	 * binary decision tree and tests 3 first; the firmware tests 0, then 10,
	 * then 3, then 13 in a straight line.
	 *
	 * The two constants in the `||' are written the opposite way round from
	 * the order they are tested in: GCC emits the second operand first. */
	if(status == BDB_COMMISSION_STA_SUCCESS){
		app_retryTimerStop();
		nv_resetAppModules();
		if(appNwkHooks.onCommissioned){
			appNwkHooks.onCommissioned();
		}
	}else if(status == BDB_COMMISSION_STA_NO_NETWORK ||
	         status == BDB_COMMISSION_STA_TCLK_EX_FAILURE){
		if(appNwkHooks.onJoinFailed){
			appNwkHooks.onJoinFailed();
		}
		app_nwkActionRetry();
	}else if(status == BDB_COMMISSION_STA_FORMATION_DONE){
		zb_rejoinReq(NLME_REJOIN_METHOD_REJOIN, zb_apsChannelMaskGet());
		if(appNwkHooks.onFormationDone){
			appNwkHooks.onFormationDone();
		}
	}
}
