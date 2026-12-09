/* Original boot values. All attribute pointers refer to members of these
 * objects, so reads/writes through ZCL and application code share storage. */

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
#include "app_attributes.h"

appBasicAttrs_t appBasicAttrs __attribute__((aligned(4))) = {
	.zclVersion = 3,
	.appVersion = 0x70,
	.stackVersion = 2,
	.hwVersion = 0,
	.manuName = {7, 'Z', 'b', 'e', 'a', 'c', 'o', 'n'},
	.modelId = {6, 'T', 'S', '0', '1', '1', 'F'},
	/* Length 6 includes the NUL after the five visible characters. */
	.swBuildId = {6, '1', '.', '0', '.', '5', 0},
	.powerSource = 1,
	.deviceEnable = 1,
};

/* The measurements are reported in whole volts, milliamps and watts, so
 * every multiplier is 1 and only the current divisor differs from 1. */
appElecAttrs_t appElecAttrs __attribute__((aligned(4))) = {
	.rmsVoltage = 0,
	.rmsCurrent = 0,
	.activePower = 0,
	.acVoltageMultiplier = 1,
	.acVoltageDivisor = 1,
	.acCurrentMultiplier = 1,
	.acCurrentDivisor = 1000,
	.acPowerMultiplier = 1,
	.acPowerDivisor = 1,
	.acVoltageOverload = 265,
	.acCurrentOverload = 17,
	.acActivePowerOverload = 30000,
};

appOnOffAttrs_t appOnOffAttrs __attribute__((aligned(4))) = {
	.onTime = 0,
	.offWaitTime = 0,
	.startUpOnOff = 0,
	.powerOnBehavior = 0,
	.indicatorMode = 3,
	.childLock = 0,
	.onOff = 0,
	.globalSceneControl = 1,
};

/* Private timed-off state starts zeroed separately from the cluster values. */
/* onTimeTicks is part of appMeteringAttrs' overlapping storage; see app_zcl_data.c. */
u16 appOnOffOffWaitTicks __attribute__((aligned(4)));
void *appOnOffTimedOffTimer __attribute__((aligned(4)));
