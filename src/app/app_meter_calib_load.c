/*
 * app_meter_calib_load.c -- loading the metering calibration at start-up.
 *
 * app_hwInit calls this. Its own translation unit for the usual reason: the
 * body is one call, and with it visible GCC would inline it away.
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


/* Load the metering calibration from NV at start-up (app_hwInit). */
void app_meterCalibLoad(void)
{
	app_meterCalibLoadFromNv();
}
