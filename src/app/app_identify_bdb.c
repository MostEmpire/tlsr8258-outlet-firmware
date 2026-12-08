/*
 * app_identify_bdb.c -- the BDB layer's identify callback.
 *
 * Slot 2 of appBdbAppCb. It only narrows its three arguments and forwards them,
 * so it is its own translation unit -- with app_identifySet visible GCC would
 * inline it and the call would disappear.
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
#include "app_bdb.h"
#include "app_zcl.h"


/* BDB's identify callback (appBdbAppCb slot 2): forward to app_identifySet. */
void app_bdbIdentifyCb(u8 endpoint, u16 srcAddr, u16 identifyTime)
{
	app_identifySet(endpoint, srcAddr, identifyTime);
}
