/*
 * app_attrs_load.c -- the startup hook that restores the saved attributes.
 *
 * Its own translation unit, for the usual reason: the body is a single call, so
 * GCC would inline it into any caller that could see it, and app_zclRegister
 * calls it.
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


/* Restore the saved attribute record (appAttrsLoadFromNv); app_zclRegister
 * calls it once, after zcl_init. */
void app_attrsLoad(void)
{
	appAttrsLoadFromNv();
}
