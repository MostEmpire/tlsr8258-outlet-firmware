/*
 * app_user_init.c -- the application half of start-up.
 *
 * user_init calls this after zb_init, so the stack exists by the time these
 * four run: register the clusters, install the network hooks, put the
 * manufacturer code into the node descriptor so ZDO queries answer with it, and
 * bring up the OTA client.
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
#include "sdk_af.h"
#include "sdk_ota.h"
#include "app_init.h"
#include "app_nwk_hooks.h"
#include "app_zcl.h"
#include "app_ota.h"
#include "app_zcl_tables.h"     /* appSimpleDesc */

/* Reported in the node descriptor and in every manufacturer-specific frame. */
#define APP_MANUFACTURER_CODE  0x1141

/* ota.h */
#define OTA_TYPE_CLIENT        0


/* The application half of start-up, after zb_init: clusters, network hooks,
 * the node descriptor's manufacturer code, and the OTA client. */
void user_app_init(void)
{
	app_zclRegister();
	app_nwkHooksInstall();

	af_nodeDescManuCodeUpdate(APP_MANUFACTURER_CODE);

	/* The SDK samples' idiom: the descriptor is a const table and ota.h
	 * takes it non-const, so the const is cast away at the call. */
	ota_init(OTA_TYPE_CLIENT, (af_simple_descriptor_t *)&appSimpleDesc,
	         &appOtaPreamble, &appOtaCb);
}
