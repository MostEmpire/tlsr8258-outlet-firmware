/*
 * zcl_reporting_nv.c -- write the ZCL reporting table to NV.
 *
 * The SDK's zigbee/zcl/zcl_nv.c zcl_reportingTab_save() is three lines and this
 * is the same three lines. What differs is what they compile to, because two
 * things around them changed, and both are recoverable from the image:
 *
 *   the NV module number      3 in the SDK, 7 here
 *   sizeof(zcl_reportingTab_t)  149 in the SDK, 641 here
 *
 * The size is the interesting one. 641 = 1 + 16 * 40, and both numbers are
 * stated outright by zcl_reportCfgInfoEntryFreeGet at 0x7900, which walks the
 * table with `tadds r2, #40' and stops at `tcmp r3, #16'. So the reporting
 * table holds 16 entries here against the SDK's 4, and an entry is 40 bytes
 * against the SDK's 37.
 *
 * The entry layout itself now lives in zcl_reporting_tab.h, together with the
 * four functions that manage the table -- it was written down twice, and the
 * table is more the reporting code's business than this file's.
 *
 * Only sizeof() reaches the code below, so the unidentified fields cost
 * nothing here; they are written down because the next function to be
 * reconstructed will need them.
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
#include "zcl_reporting_tab.h"
#include "sdk_drv_nv.h"
#include "sdk_string.h"
#include "zcl_reporting.h"

/* proj/drivers/drv_nv.h. nv_sts_t itself now lives in fw.h, where round 194
 * moved it so that every function returning an NV status can say so. */
#define NV_ITEM_ZCL_REPORT  0x20

/*
 * The SDK saves this table to NV_MODULE_ZCL, 3. This build passes 7 -- observed
 * directly at the call -- which is the module the SDK calls NV_MODULE_KEYPAIR
 * and sizes at four sectors. The other modules seen in the image (APS 2, OTA 5)
 * match the SDK and zcl_scene_tab.c keeps the scene table in module 7 too, so
 * it is not the enum that moved: this firmware put its two large ZCL tables in
 * the big module. Until round 583 this file said so by defining NV_MODULE_ZCL
 * as 7, while app_nv.c defined it as 3.
 */
nv_sts_t zcl_reportingTab_save(void)
{
	nv_sts_t st = NV_SUCC;

	st = nv_flashWriteNew(1, NV_MODULE_KEYPAIR, NV_ITEM_ZCL_REPORT,
			      sizeof(zcl_reportingTab_t), (u8 *)&reportingTab);

	return st;
}

/*
 * The load side, and the reason it is not a plain read: prevData is the last
 * value each entry reported, and it is meaningless across a reboot. Restoring
 * it from NV would make the first comparison after start-up measure a change
 * against a value from before the power cycle, so every entry's copy is
 * cleared while the configured intervals and reportable changes are kept.
 *
 * The entry stride is what identifies the fields being zeroed: the firmware
 * computes tab + 32 + 40 * i and writes eight bytes from there, and 32 is
 * prevData's offset inside a 40-byte entry.
 *
 * Byte-exact, and it was not register allocation that stood in the way.
 *
 * This sat parked at ten differing bytes for many rounds with a note blaming
 * one register, and three pointer spellings were tried against it. The real
 * cause was the signature: the function returns nv_flashReadNew's status, and
 * it was declared `void'. The firmware never moves the value -- it leaves it in
 * r0 across a loop that happens not to touch r0 -- so nothing in the
 * disassembly looks like a return, and declaring `void' let this build reuse r0
 * and shift the allocation by exactly those ten bytes.
 *
 * The tree said so all along: zcl_reporting.c declared it `u8' and tested the
 * result, while this file defined it `void'. A declaration and a definition that
 * disagree is a bug the compiler cannot see across translation units, and here
 * it was also the answer.
 */
u8 zcl_reportingTabLoad(void)
{
	u8 status;
	u8 i;

	status = nv_flashReadNew(1, NV_MODULE_KEYPAIR, NV_ITEM_ZCL_REPORT,
			sizeof(zcl_reportingTab_t), (u8 *)&reportingTab);

	for(i = 0; i < reportingTab.reportNum; i++){
		memset(reportingTab.reportCfgInfo[i].prevData, 0,
		       REPORTABLE_CHANGE_MAX_ANALOG_SIZE);
	}

	return status;
}
