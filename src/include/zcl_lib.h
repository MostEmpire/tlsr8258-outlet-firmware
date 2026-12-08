/*
 * zcl_lib.h -- the cluster-library entry points the application calls, from
 * the reconstructed units in src/lib: zcl_group_register.c, zcl_onoff.c,
 * zcl_scene_register.c and zcl_rx.c.
 *
 * zcl_onoff.c itself is built against the SDK's zcl_include.h, which declares
 * zcl_onOff_register the same way (status_t is u8), so it does not include this.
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
#ifndef ZCL_LIB_H
#define ZCL_LIB_H
#include "fw.h"
#include "zcl_types.h"   /* zclAttrInfo_t, cluster_forAppCb_t */

status_t zcl_group_register(u8 endpoint, u16 manuCode, u8 arrtNum,
                            const zclAttrInfo_t attrTbl[], cluster_forAppCb_t cb);
status_t zcl_onOff_register(u8 endpoint, u16 manuCode, u8 attrNum,
                            const zclAttrInfo_t attrTbl[], cluster_forAppCb_t cb);
status_t zcl_scene_register(u8 endpoint, u16 manuCode, u8 attrNum,
                            const zclAttrInfo_t attrTbl[], cluster_forAppCb_t cb);

/* zcl_rx.c: the endpoint's AF receive callback. */
void zcl_rx_handler(void *pData);

#endif /* ZCL_LIB_H */
