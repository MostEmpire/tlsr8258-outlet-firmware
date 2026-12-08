/*
 * zcl_reporting.h -- the ZCL attribute-reporting entry points the rest of the
 * firmware calls: lib/zcl_reporting.c, and the table's NV load in
 * lib/zcl_reporting_nv.c. The table itself is in zcl_reporting_tab.h.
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
#ifndef ZCL_REPORTING_H
#define ZCL_REPORTING_H
#include "fw.h"

void zcl_reportingTabInit(void);
void zcl_reportAttrChanged(u8 endpoint, u16 clusterId, u16 attrId);
void reportAttrStartAll(void);
void reportAttrChangeCheck(void);
u8   reportAttrActiveNumGet(void);

/* lib/zcl_reporting_nv.c */
u8   zcl_reportingTabLoad(void);

#endif
