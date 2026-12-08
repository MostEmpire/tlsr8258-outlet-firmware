/*
 * app_meter_util.c -- one-line helpers on the metering block.
 *
 * Separate from app_meter_calib.c for the usual reason: the body is a single
 * store, GCC inlines that into any caller it can see, and the firmware calls it.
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

/*
 * The metering calibration block. Only the field at +4 is touched here.
 *
 * It was modelled as an accumulator until app_meterCompute was read, and it is
 * not one: +4 is voltageDiv, the divisor the CF1 sum is scaled by when SEL
 * selects voltage, and it doubles as the marker for whether the plug has been
 * calibrated at all. app_meterCompute skips the whole scaling and reports raw
 * counts while it is below 1.0, and app_meterIsUncalibrated exists to ask that
 * question. Writing zero here therefore does not clear a running total -- it
 * declares the calibration invalid, which is exactly what the factory check
 * wants when the reference load does not read back correctly.
 *
 * The shared complete layout is in app_meter.h.
 */

extern appMeterCalib_t appMeterCalib __attribute__((aligned(4))); /* alignment view: this unit sees it 4-aligned */

void app_meterCalibInvalidate(void)
{
	appMeterCalib.voltageDiv = 0;
}
