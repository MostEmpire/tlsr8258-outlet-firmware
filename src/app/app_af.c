/*
 * app_af.c -- the application's side of endpoint registration.
 *
 * Three small pieces of plumbing between Tuya's code and the Telink AF layer.
 *
 * app_nwkHooksSet copies a 32-byte block of function pointers into appNwkHooks,
 * which the BDB callbacks then read. The complete table is shared with its
 * producers and consumers through app_nwk_hooks.h.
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
#include "sdk_string.h"
#include "sdk_zcl.h"
#include "app_zcl.h"
#include "zcl_lib.h"
#include "app_runtime.h"

#include "app_nwk_hooks.h"

#include "af_types.h"           /* af_endpoint_cb_t, af_dataCnf_cb_t */


void app_nwkHooksSet(const void *hooks)
{
	memcpy(&appNwkHooks, hooks, sizeof(appNwkHooks));
}

/*
 * The confirm callback every endpoint is registered with. It forwards one byte
 * out of the confirm structure -- offset 11, the status -- and only if a hook
 * has been installed.
 */
void app_afDataCnfCb(void *p)
{
	if(appDataCnfHook){
		appDataCnfHook(((u8 *)p)[11]);
	}
}

/*
 * Register an endpoint and its cluster list together. Every endpoint gets the
 * same two callbacks, which is the reason this exists rather than the two calls
 * being made at each site.
 */
void app_endpointRegister(u8 endpoint, void *simpleDesc, u8 clusterNum,
                          void *clusterList)
{
	af_endpointRegister(endpoint, simpleDesc, zcl_rx_handler, app_afDataCnfCb);
	zcl_register(endpoint, clusterNum, clusterList);
}
