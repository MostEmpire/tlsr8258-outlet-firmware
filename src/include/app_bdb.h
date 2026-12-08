/*
 * app_bdb.h -- the callbacks the application hands the BDB layer in
 * appBdbAppCb: app_bdb.c, app_findbind.c and app_identify_bdb.c.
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
#ifndef APP_BDB_H
#define APP_BDB_H
#include "fw.h"
#include "bdb_commission.h"  /* findBindDst_t */

/* app_network_data.c: what user_init hands bdb_init. */
extern bdb_commissionSetting_t appBdbCommissionSetting;
extern bdb_appCb_t appBdbAppCb;

/* app_bdb.c */
void app_bdbInitCb(u8 status, u8 joinedNetwork);
void app_bdbCommissioningCb(u8 status, void *arg);

/* app_identify_bdb.c */
void app_bdbIdentifyCb(u8 endpoint, u16 srcAddr, u16 identifyTime);

/* app_findbind.c */
void app_bdbFindBindSuccessCb(findBindDst_t *pDstInfo, u8 srcEndpoint);

#endif /* APP_BDB_H */
