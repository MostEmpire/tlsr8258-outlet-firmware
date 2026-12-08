/*
 * app_report_cfg.c -- the reporting configuration the plug ships with.
 *
 * app_defaultReportingCfgApply walks a table of thirteen-byte entries and hands
 * each to the BDB layer as a default reporting configuration. The profile is
 * not in the table because every entry uses the same one -- Home Automation,
 * 0x0104 -- so it is supplied here.
 *
 * Thirteen bytes is the packed size of the entry below, and the firmware reads
 * every wide field a byte at a time, which is what an unaligned packed struct
 * compiles to.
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
#include "sdk_bdb.h"
#include "app_zcl_tables.h"
#include "zcl_reporting.h"
#include "af_profiles.h"


/*
 * Hand count default reporting configurations to BDB, all under the Home
 * Automation profile. app_zclRegister calls it with appDefaultReportCfg.
 */
void app_defaultReportingCfgApply(u8 count, appReportCfg_t *tab)
{
	int i;

	for(i = 0; i < count; i++){
		bdb_defaultReportingCfg(tab[i].endpoint, HA_PROFILE_ID,
		                        tab[i].clusterId, tab[i].attrId,
		                        tab[i].minInterval, tab[i].maxInterval,
		                        tab[i].reportableChange);
	}
}

/*
 * Its own entry point rather than a direct call, and it has to be: with the
 * body visible GCC would inline the single call away, and user_app_init calls
 * this.
 */
void app_reportingTabInit(void)
{
	zcl_reportingTabInit();
}
