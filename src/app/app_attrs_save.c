/*
 * app_attrs_save.c -- the entry point the rest of the application calls to
 * persist the attribute set.
 *
 * Its own translation unit: the body is one call, so with appAttrsSaveToNv
 * visible GCC would inline it and this address would not exist.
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
#include "app_persistence.h"


/* Write the attribute record to NV now (appAttrsSaveToNv). The deferred path
 * is appAttrsSaveRequest. */
void appAttrsSave(void)
{
	appAttrsSaveToNv();
}
