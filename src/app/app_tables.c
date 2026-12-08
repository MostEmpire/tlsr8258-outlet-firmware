/*
 * app_tables.c -- the application's constant tables.
 *
 * These are flash constants the code reads but never writes, and they were
 * carried as carved bytes until they were identified. Each is confirmed by
 * something outside itself:
 *
 *   appSimpleDesc      the coordinator's own discovery of this device reports
 *                      "EP 1 profile=0x0104 device=0x0051 in=11 out=1", which
 *                      is this structure field for field
 *   appInClusterList   the same capture lists exactly these eleven clusters
 *   daysPerMonth       app_calendarUpdateCb copies it to the stack and patches
 *                      February to 29 in a leap year
 *   appBase64Alphabet  the standard alphabet, indexed by app_base64Encode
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
#include "app_zcl_tables.h"
#include "app_schedule.h"           /* daysPerMonth */
#include "app_base64.h"             /* appBase64Alphabet */
#include "af_profiles.h"

#define HA_DEV_SMART_PLUG          0x0051
#define APP_DEVICE_VERSION         1

/*
 * Eleven server clusters. 0xE000 is Tuya's own, 0x1888 is the second
 * manufacturer cluster, and 0x1000 is touchlink commissioning.
 */
const u16 appInClusterList[] __attribute__((aligned(4))) = {
	0x0000,   /* Basic                */
	0x0003,   /* Identify             */
	0x0004,   /* Groups               */
	0x0005,   /* Scenes               */
	0x0006,   /* On/Off               */
	0x000a,   /* Time                 */
	0xe000,   /* Tuya private         */
	0x0702,   /* Metering             */
	0x0b04,   /* Electrical measurement */
	0x1000,   /* Touchlink commissioning */
	0x1888,   /* Tuya private         */
};

/* One client cluster: OTA upgrade, which is how the device is a client. */
const u16 appOutClusterList[] __attribute__((aligned(4))) = {
	0x0019,   /* OTA upgrade */
};

const af_simple_descriptor_t appSimpleDesc __attribute__((aligned(4))) = {
	HA_PROFILE_ID,
	HA_DEV_SMART_PLUG,
	APP_ENDPOINT,
	APP_DEVICE_VERSION,
	0,        /* reserved, the other half of the version byte */
	sizeof(appInClusterList) / sizeof(appInClusterList[0]),
	sizeof(appOutClusterList) / sizeof(appOutClusterList[0]),
	appInClusterList,
	appOutClusterList,
};

/* Common-year month lengths; the leap day is handled by the caller. */
const u8 daysPerMonth[12] __attribute__((aligned(4))) = {
	31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31,
};

const char appBase64Alphabet[] __attribute__((aligned(4))) =
	"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
