/*
 * sdk_ota.h -- the OTA client, zigbee/ota/ota.h:207-211, defined in
 * zigbee/ota/ota.c (compiled by the source-only build).
 *
 * ota_init's record types are the SDK's ota_preamble_t and ota_callBack_t,
 * which app_ota.h models as appOtaPreamble_t and appOtaCallbacks_t; the type
 * argument is ota_type_e, one byte under -fshort-enums.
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
#ifndef SDK_OTA_H
#define SDK_OTA_H
#include "fw.h"
#include "app_ota.h"                    /* appOtaPreamble_t, appOtaCallbacks_t */
#include "af_simple_descriptor.h"       /* af_simple_descriptor_t */

void ota_init(u8 type, af_simple_descriptor_t *simpleDesc,
              appOtaPreamble_t *otaPreamble,
              appOtaCallbacks_t *cb);                   /* :207 */
void ota_queryStart(u16 seconds);                       /* :208 */
void ota_mcuReboot(void);                               /* :210 */
void ota_upgradeAbort(void);                            /* :211 */

/* zigbee/ota/otaEpCfg.c:75, the OTA cluster's image upgrade status. */
extern u8 zcl_attr_imageUpgradeStatus;

#endif
