/*
 * app_meter.c -- the energy accumulator and the flash-write request it raises.
 *
 * The plug measures instantaneous power and has to turn that into the Metering
 * cluster's CurrentSummationDelivered, which counts whole units of 10 Wh. This
 * is where that conversion happens: watt-seconds go in, the remainder is carried
 * in appEnergyAccumWs, and every 36000 W.s -- exactly 10 Wh -- moves the
 * summation on by one.
 *
 * The write to flash is deliberately not done here. Incrementing the summation
 * only raises a flag; app_task notices it, starts a 200 ms timer, and the timer
 * ends in appAttrsSaveToNv. A plug under load steps its total every few seconds,
 * so coalescing the requests is what keeps that from becoming a flash write
 * every few seconds. The save path still writes after a successful read even
 * when the stored record already matches; see app_nv.c.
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
#include "app_attributes.h"
#include "app_meter.h"

#define WATT_SECONDS_PER_UNIT   36000u    /* 10 Wh, the summation unit */

extern u32 appEnergyAccumWs __attribute__((aligned(4)));
/*
 * Add deltaWs watt-seconds to the energy accumulator. Each full 36000 W.s
 * (10 Wh) increments CurrentSummationDelivered and requests a deferred NV
 * save. At most one unit is taken per call. app_meterResult feeds it once per
 * measurement run, with the active power.
 */
void app_energyAccumulate(u32 deltaWs)
{
	u32 acc;

	if(deltaWs == 0){
		return;
	}

	acc = appEnergyAccumWs + deltaWs;
	appEnergyAccumWs = acc;

	/* One unit at a time: the caller is fed often enough that a single delta
	 * never spans two, and the firmware tests once rather than looping. */
	if(acc > WATT_SECONDS_PER_UNIT - 1){
		acc -= WATT_SECONDS_PER_UNIT;
		appEnergyAccumWs = acc;

		/* The attribute is a UINT48; only the low word is carried here. */
		zclMetering_current_summation_deliverd++;

		appAttrsSaveRequest();
	}
}
