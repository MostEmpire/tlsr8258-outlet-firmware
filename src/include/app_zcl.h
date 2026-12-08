/*
 * app_zcl.h -- the application's ZCL side: registration (app_zcl_register.c,
 * app_af.c), the cluster callbacks (app_basic.c, app_identify.c, app_scene.c)
 * and incoming-message handling (app_zcl_incoming.c). The On/Off cluster is in
 * app_onoff.h, the reporting defaults in app_zcl_tables.h.
 *
 * Does not include app_zcl_tables.h; units that need the tables include it.
 * (Until round 582 app_user_init.c declared appSimpleDesc as a byte array,
 * which that header's typed declaration would have contradicted.)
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
#ifndef APP_ZCL_H
#define APP_ZCL_H
#include "fw.h"
#include "zcl_types.h"        /* zclIncoming_t, zclIncomingAddrInfo_t */

/* app_zcl_register.c */
void app_zclRegister(void);

/* app_af.c */
void app_endpointRegister(u8 endpoint, void *simpleDesc, u8 clusterNum,
                          void *clusterList);

/* app_report_cfg.c is declared in app_zcl_tables.h, beside appReportCfg_t. */

/* app_basic.c */
u8   app_basicCb(void *pAddrInfo, u8 cmdId, void *cmdPayload);
void app_setManufacturerName(u8 *p);
void app_setModelId(u8 *p);
void app_setRmsVoltage(u16 v);
void app_setRmsCurrent(u16 v);
void app_setActivePower(u16 v);

/* app_identify.c */
void app_identifySet(u8 endpoint, u16 srcAddr, u16 identifyTime);
s32  app_identifyTimerCb(void *arg);

/*
 * app_scene.c. app_zcl_clusters.c declares this callback with a void* first
 * argument, as the cluster_forAppCb_t it is stored as, and defines
 * APP_SCENECB_UNTYPED to keep this typed form out of its way. The two
 * vendor units disagreed the same way (verify.py EXPECTED_PROTOS).
 */
#ifndef APP_SCENECB_UNTYPED
u8   app_sceneCb(zclIncomingAddrInfo_t *pAddrInfo, u8 cmdId, void *cmdPayload);
#endif

/*
 * app_zcl_incoming.c. app_zcl_register.c, which hands it to zcl_init, declares
 * it with a void* argument and defines APP_ZCLPROCESSINCOMING_UNTYPED to keep
 * this typed form out of its way (verify.py EXPECTED_PROTOS).
 */
#ifndef APP_ZCLPROCESSINCOMING_UNTYPED
void app_zclProcessIncoming(zclIncoming_t *pInHdlrMsg);
#endif

#endif /* APP_ZCL_H */
