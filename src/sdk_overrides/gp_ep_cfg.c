/*
 * gp_ep_cfg.c -- what this firmware keeps of the SDK's zigbee/gp/gpEpCfg.c.
 *
 * One attribute: the proxy table's size. It is writable here as in the SDK
 * (gpEpCfg.c:87; zcl_greenPower_attr.c has a const copy), and 5 is the SDK's
 * GPP_MAX_PROXY_TABLE_ENTRIES.
 *
 * Until round 591 this sat in src/libzb/gp_storage.c with the library's own
 * Green Power state. It is not the library's: the vendor libzb_router.a
 * imports it, so a stock SDK project defines it, and the rebuilt library
 * defining it too would be a duplicate there (tools/build_libs.py).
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
#include "gp_ep_cfg.h"

u8 zclGpAttr_gppMaxProxyTabEntries = 5;
