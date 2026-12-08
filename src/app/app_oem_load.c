/*
 * app_oem_load.c -- reading the OEM strings back.
 *
 * Its own translation unit, and it has to be: the body is one call and a test,
 * so GCC inlines it into app_setNamesFromOem wherever it can see it, where the
 * firmware calls it.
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
#include "app_oem.h"


/* Reports whether anything was programmed, by the first byte. */
u8 app_oemInfoLoad(u8 *buf, u8 len)
{
	app_oemInfoRead(buf, len);
	return buf[0] != 0xff;
}

