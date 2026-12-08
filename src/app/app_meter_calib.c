/*
 * app_meter_calib.c -- the production check that the meter reads a known load.
 *
 * This is not runtime overload protection, which is what it looked like at
 * first sight: it forces the relay off, and that is easy to mistake for a trip.
 * The three constants in appMeterLimits settle it. They are 87.2, 396 and 220,
 * and they describe one load: 220 V at 0.396 A is 87.1 W. The plug is being
 * shown a reference load and asked whether it agrees, within 9 W, 29 mA and 4 V.
 *
 * When all three agree it *saves* the metering calibration -- NV module 9, item
 * 0xC1, the 24-byte block at 0x74000 that every factory dump carries -- turns
 * the output off and blinks output channel 0 three times. The direction matters
 * and was recorded backwards at first: the routine reads the stored item only to
 * compare, then writes RAM over it. The reference load has just proved the
 * calibration good, so this is where it is committed to flash.
 *
 * Either way it returns -1, so whatever timer drives it runs once.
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
#include "app_onoff.h"
#include "app_output.h"
#include "app_meter.h"
#include "app_attributes.h"
#include "app_persistence.h"

/* appElecAttrs: the plain declaration from app_attributes.h, with no
 * alignment view here, unlike app_basic.c: the firmware reads these
 * three fields byte-wise in this function (ldrb, ldrb, lsl, orr) and with a
 * halfword load in the setters, so the two translation units see the object
 * through different declarations. Under -fpack-struct an unaligned struct is
 * byte-accessed, which is what this needs. */

/* +0 watts, +4 milliamps, +8 volts. These are appMeterCalib + 24; the block
 * also carries the parameters the NV calibration item supplies. */
extern appMeterLimits_t appMeterLimits __attribute__((aligned(4)));

/* TOL_* and BLINK_* are app_meter.h's. The tshftrs that narrows each
 * difference is LSR, not ASR -- this function uses `tasrs' only for the signed
 * activePower load. An earlier reading of that pair as signed put an s8 here;
 * u8 reproduces the same bytes and is what the instruction actually says. */

/*
 * |a - b|, narrowed to a byte. The (u32) before the (u8) is not decoration: the
 * float is converted by __fixunssfsi -- the *unsigned* helper -- and only then
 * narrowed. `>=' rather than `>' because __gtsf2's result is tested with `jge',
 * so the equal case takes the a-b arm.
 */
static u8 absDiffU8(float a, float b)
{
	return (u8)(u32)((a >= b) ? (a - b) : (b - a));
}

/*
 * The factory check, run once 1.1 s after app_meterReportRaw installs a
 * calibration (user timer, one-shot). If any of power, voltage or current
 * still reads zero it returns 0, and the timer runs it again. Otherwise each
 * is compared with the reference load (TOL_* in app_meter.h). On a mismatch
 * the measurements are dropped and the calibration invalidated; when all
 * three agree the calibration is saved to NV, the relay is switched off and
 * channel 0 blinks three times. Returns -1 in both cases.
 */
s32 app_meterLimitCheck(void *arg)
{
	/* volt and curr are u16 fields but are held here as int: the firmware
	 * converts all three with __floatsisf, the signed helper, so the value
	 * reaching the conversion is a signed int. power keeps its own type
	 * because the firmware sign-extends that one on load. */
	int volt, curr;
	s16 power;

	power = appElecAttrs.activePower;
	if(power == 0){
		return 0;
	}
	volt = appElecAttrs.rmsVoltage;
	if(volt == 0){
		return 0;
	}
	curr = appElecAttrs.rmsCurrent;
	if(curr == 0){
		return 0;
	}

	if(absDiffU8((float)power, appMeterLimits.refPower) > TOL_POWER){
		app_clearMeasurements();
		return -1;
	}
	if(absDiffU8((float)volt, appMeterLimits.refVoltage) > TOL_VOLTAGE){
		app_clearMeasurements();
		return -1;
	}
	if(absDiffU8((float)curr, appMeterLimits.refCurrent) > TOL_CURRENT){
		app_clearMeasurements();
		return -1;
	}

	app_meterCalibSaveToNv();
	app_onOffSet(0);
	app_blinkCh0(BLINK_COUNT, BLINK_MS, BLINK_MS);
	return -1;
}
