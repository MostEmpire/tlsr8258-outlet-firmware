/*
 * app_meter_report.c -- where a finished measurement goes.
 *
 * This is the callback app_hwInit hands to app_meterInit, so it is the far end
 * of the whole metering chain: pulses counted by the interrupts, summed over ten
 * 100 ms windows, scaled by app_meterCompute, and finally written into the ZCL
 * attributes here.
 *
 * It also settles what SEL means, independently of the calibration block. Level
 * zero goes to RMS current and level one to RMS voltage, which is the same way
 * round as the divisor app_meterCompute picks for each.
 *
 * Active power is written on every run regardless, because CF -- unlike CF1 --
 * measures the same quantity whichever way SEL is set. It is passed on twice:
 * once as the attribute and once to the energy accumulator, which integrates it
 * into the summation attribute.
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
#include "app_zcl.h"


/*
 * The appMeterResultCb_t for a finished, scaled run: CF1's value becomes RMS
 * voltage (selLevel 1) or RMS current (selLevel 0); the power is written and
 * also accumulated into the energy total.
 */
void app_meterResult(u16 power, u16 cf1Value, u8 selLevel)
{
	/* Written with the voltage case first. The two spellings are not
	 * interchangeable here: the firmware keeps the current call inline and
	 * branches away for voltage, and testing for zero instead swaps them. */
	if(selLevel != 0){
		app_setRmsVoltage(cf1Value);
	}else{
		app_setRmsCurrent(cf1Value);
	}

	app_setActivePower(power);
	app_energyAccumulate(power);
}
