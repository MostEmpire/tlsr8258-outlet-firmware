/* Boot calibration defaults are overwritten only after a successful NV load.
 * Reference-load values come from the original initializer. The 18 accessed
 * bytes are modeled explicitly; subsequent unreferenced zeros are not assigned
 * invented calibration fields. */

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
#include "app_meter.h"

appMeterCalib_t appMeterCalib __attribute__((aligned(4))) = {
	.currentDiv = 0.0f,
	.voltageDiv = 0.0f,
	.powerDiv = 0.0f,
	.currentMul = 1,
	.voltageMul = 1,
	.powerMul = 1,
	.voltageMax = 270,
	.voltageMin = 75,
	.currentMax = 20500,
};

appMeterLimits_t appMeterLimits __attribute__((aligned(4))) = {
	.refPower = 87.2f,
	.refCurrent = 396.0f,
	.refVoltage = 220.0f,
	.powerMul = 36,
	.currentMul = 200,
	.voltageMul = 5,
};

appMeterSamples_t appMeterSamples __attribute__((aligned(4)));
appMeterCalibSamples_t appMeterCalibSamples __attribute__((aligned(4)));
u32 appEnergyAccumWs __attribute__((aligned(4)));
/* Zero at every start: self-calibration is never armed across a reboot. */
u8 appMeterCalibArmed;
