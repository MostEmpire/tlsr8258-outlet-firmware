/* Application commissioning data reconstructed from the SRAM initializer.
 * Source-link inputs; the legacy comparison build still owns these bytes in
 * sram_data.S. No fixed-address definitions are used by this source. */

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
#include "app_bdb.h"
#include "app_nwk_hooks.h"
#include "bdb_commission.h"
#include "security_keys.h"
#include "sdk_zb_config.h"


/* Security-service key selectors: SS_GLOBAL_LINK_KEY and MASTER_KEY. */
#define APP_GLOBAL_LINK_KEY 1
#define APP_MASTER_KEY      4

bdb_commissionSetting_t appBdbCommissionSetting __attribute__((aligned(4))) = {
	.linkKey = {
		.tcLinkKey = {(u8 *)tcLinkKeyCentralDefault, APP_GLOBAL_LINK_KEY},
		.distributeLinkKey = {(u8 *)linkKeyDistributedMaster, APP_MASTER_KEY},
		.touchLinkKey = {(u8 *)touchLinkKeyMaster, APP_MASTER_KEY},
	},
	.touchlinkEnable = 1,
	.touchlinkChannel = 26,
	.touchlinkLqiThreshold = 207,
};

bdb_appCb_t appBdbAppCb __attribute__((aligned(4))) = {
	app_bdbInitCb,
	app_bdbCommissioningCb,
	app_bdbIdentifyCb,
	app_bdbFindBindSuccessCb,
	0,
};

appNwkHooks_t appNwkHooks __attribute__((aligned(4)));
