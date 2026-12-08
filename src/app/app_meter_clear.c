/*
 * app_meter_clear.c -- dropping the three measurements.
 *
 * Its own translation unit. Kept out of app_meter_calib.c because the two
 * objects together made ld allocate 288 bytes for a 272-byte section and the
 * link failed on an overlap; kept out of app_meter_util.c because it calls
 * app_meterCalibInvalidate and the firmware calls rather than inlines it.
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
#include "app_meter.h"
#include "app_onoff.h"
#include "app_persistence.h"
#include "app_attributes.h"


/*
 * Drop the three measurements. The store order is the firmware's: active power
 * first, then voltage, then current -- and byte-wise, like every other access
 * to this object in this file.
 */
void app_clearMeasurements(void)
{
	app_meterCalibInvalidate();
	appElecAttrs.activePower = 0;
	appElecAttrs.rmsVoltage = 0;
	appElecAttrs.rmsCurrent = 0;
}
