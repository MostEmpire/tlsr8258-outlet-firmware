/*
 * sdk_zcl_clusters.h -- the SDK cluster modules this firmware registers, under
 * zigbee/zcl/: general/zcl_basic, zcl_identify, zcl_time, zcl_group and
 * zcl_scene, smart_energy/zcl_metering and measument_sensing/
 * zcl_electrical_measurement. All are compiled by the source-only build.
 *
 * The group and scene command handlers are the clusters' own incoming-command
 * handlers, which the reconstructed register functions install; their headers
 * do not declare them, so they come from the definitions. They take a
 * zclIncoming_t * (zcl_types.h); status_t is fw.h's u8.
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
#ifndef SDK_ZCL_CLUSTERS_H
#define SDK_ZCL_CLUSTERS_H
#include "fw.h"
#include "zcl_types.h"          /* zclAttrInfo_t, cluster_forAppCb_t,
                                   zclIncoming_t */
#include "af_types.h"           /* epInfo_t */

/* zcl_time.h:37. The Time cluster's LocalTime attribute. */
#define ZCL_ATTRID_LOCAL_TIME                0x0007

status_t zcl_basic_register(u8 endpoint, u16 manuCode, u8 attrNum,
                            const zclAttrInfo_t attrTbl[],
                            cluster_forAppCb_t cb);     /* zcl_basic.h:154 */
status_t zcl_identify_register(u8 endpoint, u16 manuCode, u8 attrNum,
                               const zclAttrInfo_t attrTbl[],
                               cluster_forAppCb_t cb);  /* zcl_identify.h:179 */
status_t zcl_identify_identify(u8 srcEp, epInfo_t *pDstEpInfo,
                               u8 disableDefaultRsp, u8 seqNo,
                               u16 identifyTime,
                               u32 manuCode);           /* zcl_identify.h:192 */
status_t zcl_time_register(u8 endpoint, u16 manuCode, u8 attrNum,
                           const zclAttrInfo_t attrTbl[],
                           cluster_forAppCb_t cb);      /* zcl_time.h:44 */
status_t zcl_group_cmdHandler(zclIncoming_t *pInMsg);   /* zcl_group.c:554 */
status_t zcl_scene_cmdHandler(zclIncoming_t *pInMsg);   /* zcl_scene.c:1088 */
status_t zcl_metering_register(u8 endpoint, u16 manuCode, u8 attrNum,
                               const zclAttrInfo_t attrTbl[],
                               cluster_forAppCb_t cb);  /* zcl_metering.h:288 */
status_t zcl_electricalMeasure_register(u8 endpoint, u16 manuCode,
                                        u8 attrNum,
                                        const zclAttrInfo_t attrTbl[],
                                        cluster_forAppCb_t cb);
                                        /* zcl_electrical_measurement.h:259 */

/* zcl_identify.h:94 and :101: the Identify and Identify Query Response payloads. */
typedef struct {
	u16 identifyTime;
} zcl_identifyCmd_t;

typedef struct {
	u16 timeout;
} zcl_identifyRspCmd_t;

#endif
