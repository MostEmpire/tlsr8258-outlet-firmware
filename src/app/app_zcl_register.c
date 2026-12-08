/*
 * app_zcl_register.c -- bringing ZCL up.
 *
 * The order is: restore the reporting table from NV, install the incoming-frame
 * hook, load the saved attributes, register the endpoint with its cluster list,
 * install the default reporting configurations, apply the stored power-on
 * state, and finally tell BDB which cluster to offer for finding and binding.
 *
 * The defaults are copied onto the stack before being applied, which is what
 * fixes the array's size at twelve: 156 bytes of stack for 13-byte entries.
 * app_defaultReportingCfgApply only reads them, so the copy is pure indirection
 * -- but it is what the firmware does.
 *
 * The table itself decodes cleanly with the entry layout found in round 64:
 * On/Off reported at most every 300 s, the manufacturer attribute 0x8000 every
 * 3600 s, 0x8001 every 3000 s, and so on.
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
/* Opt out of one shared declaration this unit makes for itself; must precede every #include. */
#define APP_ZCLPROCESSINCOMING_UNTYPED  /* declared below, not by app_zcl.h */
#include "fw.h"
#include "sdk_string.h"
#include "sdk_zcl.h"
#include "app_onoff.h"
#include "app_persistence.h"
#include "bdb_commissioning_ctx.h"
#include "app_zcl.h"
#include "app_runtime.h"
#include "app_zcl_tables.h"

#define APP_REPORT_CFG_COUNT     12

/* The only cluster offered for finding and binding. */
#define FIND_BIND_CLUSTER_COUNT   1


/*
 * The reporting defaults, one entry per attribute the plug offers to report.
 * Every minimum interval is zero, so the maximum is the whole of the policy:
 * report at least this often, and sooner if the reportable change is met.
 *
 * The two groups read differently. The measurements (voltage, current, power)
 * carry a real reportable change -- 3, 300 and 5 in their attributes' own units
 * -- so they are event-driven with a slow keepalive. The settings attributes
 * carry a change of zero, which for a discrete value means any write reports,
 * and their long maxima are just a heartbeat.
 */
const appReportCfg_t appDefaultReportCfg[APP_REPORT_CFG_COUNT]
		__attribute__((aligned(4))) = {
	/* endpoint    cluster  attribute   min   max     reportable change */
	{ APP_ENDPOINT, 0x0006, 0x0000,       0,   300, {0x00, 0x00, 0x00, 0x00} }, /* OnOff             */
	{ APP_ENDPOINT, 0x0006, 0x8000,       0,  3600, {0x00, 0x00, 0x00, 0x00} }, /* childLock         */
	{ APP_ENDPOINT, 0x0006, 0x8001,       0,  3000, {0x00, 0x00, 0x00, 0x00} }, /* indicatorMode     */
	{ APP_ENDPOINT, 0x0006, 0x8002,       0,  2800, {0x00, 0x00, 0x00, 0x00} }, /* powerOnBehavior   */
	{ APP_ENDPOINT, 0x0b04, 0x0505,       0,  1000, {0x03, 0x00, 0x00, 0x00} }, /* rmsVoltage,   3 V */
	{ APP_ENDPOINT, 0x0b04, 0x0508,       0,  1200, {0x2c, 0x01, 0x00, 0x00} }, /* rmsCurrent, 300 mA*/
	{ APP_ENDPOINT, 0x0b04, 0x050b,       0,  1100, {0x05, 0x00, 0x00, 0x00} }, /* activePower,  5 W */
	{ APP_ENDPOINT, 0x0702, 0x0000,       0,   350, {0x00, 0x00, 0x00, 0x00} }, /* summation delivered */
	/*
	 * Two Tuya private attributes on cluster 0xE000. What they hold is not
	 * established -- nothing in the image reads or writes them outside the
	 * generic attribute path -- so they are named by their identifiers. Their
	 * maximum of 65520 is a deliberate near-never: 65535 would mean "do not
	 * report at all", and this is the largest interval that still reports.
	 */
	{ APP_ENDPOINT, 0xe000, 0xd001,       0, 65520, {0x00, 0x00, 0x00, 0x00} },
	{ APP_ENDPOINT, 0xe000, 0xd002,       0, 65520, {0x00, 0x00, 0x00, 0x00} },
	{ APP_ENDPOINT, 0x0006, 0x4001,       0,  2500, {0x00, 0x00, 0x00, 0x00} }, /* onTime          */
	{ APP_ENDPOINT, 0x0006, 0x4002,       0,  2600, {0x00, 0x00, 0x00, 0x00} }, /* offWaitTime     */
};

/* DELIBERATE per-unit declaration: void*, the zcl_hookFn_t it is handed over
 * as, where app_zcl_incoming.c defines a zclIncoming_t*. The vendor units
 * disagreed the same way and verify.py EXPECTED_PROTOS records it. */
void app_zclProcessIncoming(void *pInHdlrMsg);


/*
 * Register everything ZCL, from user_app_init: the reporting table, the
 * foundation hook, the saved attributes, the endpoint and its clusters, the
 * default reporting configuration, StartUpOnOff, and the find-and-bind
 * clusters.
 */
void app_zclRegister(void)
{
	appReportCfg_t defaults[APP_REPORT_CFG_COUNT];

	memcpy(defaults, appDefaultReportCfg, sizeof(defaults));

	app_reportingTabInit();
	zcl_init(app_zclProcessIncoming);
	app_attrsLoad();

	app_endpointRegister(APP_ENDPOINT, (void *)&appSimpleDesc,
	                     appZclClusterNum, (void *)zclClusterList);

	app_defaultReportingCfgApply(APP_REPORT_CFG_COUNT, defaults);

	app_onOffApplyStartUp();

	bdb_findBindMatchClusterSet(FIND_BIND_CLUSTER_COUNT, appFindBindClusters);
}
