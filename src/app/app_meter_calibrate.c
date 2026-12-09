/*
 * app_meter_calibrate.c -- deriving the calibration from the reference load.
 *
 * This is the other half of the factory pass. An uncalibrated plug reports raw
 * pulse sums instead of scaled readings (see app_meterCompute), and they arrive
 * here. Once a full set has been collected and the power reading has settled,
 * the three divisors are computed from what the reference load is known to draw
 * and written into appMeterCalib. app_meterLimitCheck is then scheduled to
 * confirm the result 1.1 seconds later, so calibrating and verifying are one
 * sequence.
 *
 * A run only counts if the two CF sums agree within five counts. The plug
 * measures current and voltage in alternate seconds, so a set is spread over
 * two runs; if the load moved between them the numbers would not belong
 * together, and the new sum simply replaces the stored one to try again.
 *
 * Each divisor is rejected if it comes out below 1.0, which is the same
 * threshold voltageDiv doubles as the "calibrated" marker for -- so a run that
 * would produce a nonsense scale leaves the plug uncalibrated rather than
 * committing it.
 *
 * The reference load is fixed (appMeterLimits: 220 V, 396 mA, 87.2 W), so the
 * divisors are only right if that load is what is plugged in. Calibration
 * therefore runs only when explicitly armed: a ZCL Write Attributes of 1 to
 * Electrical Measurement (0x0B04) attribute 0xF000, UINT8, sets
 * appMeterCalibArmed. Arming has an effect only on a plug without a valid
 * calibration (no NV record, module 9 item 0xC1, or one whose voltageDiv is
 * below 1.0); a plug that loaded its record at start-up never gets here. One
 * arming allows one derivation: the flag is cleared as soon as divisors are
 * installed, and if app_meterLimitCheck then rejects them the plug is
 * uncalibrated again and needs a new write. The flag is RAM only, so a reboot
 * disarms it. While it is clear, uncalibrated runs are discarded.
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
#include "app_user_timers.h"
#include "app_meter.h"

/* Below this the meter is reading noise rather than the reference load. */
#define MIN_CF_SUM        31

/* How far the power reading may move between the two halves of a set. */
#define MAX_CF_DRIFT      5

/* When to run app_meterLimitCheck afterwards. */
#define VERIFY_DELAY_MS   1100

/*
 * What the reference load is known to draw, and the multipliers to install with
 * the divisors derived from it. The three floats are the ones app_meter_calib.c
 * reads as appMeterLimits; the three u16 after them were only found by reading
 * this function.
 */

extern appMeterLimits_t appMeterLimits __attribute__((aligned(4)));

/* appMeterCalib keeps the plain declaration from app_meter.h, with no
 * alignment view: this function takes the object apart into bytes. */

/*
 * The sums collected so far. cfSum is kept between runs because the drift check
 * compares one run against the last; the two CF1 sums are each written by the
 * run whose SEL level selected them.
 */

extern appMeterCalibSamples_t appMeterCalibSamples __attribute__((aligned(4)));


/*
 * Narrowed to a byte before the comparison, like the float version in
 * app_meter_calib.c -- but with a strict `>' where that one has `>='. The
 * result is the same either way; the branch the firmware emits is not, and this
 * is the spelling that reproduces it.
 */
static u8 absDiffU8(u16 a, u16 b)
{
	return (u8)((a > b) ? (a - b) : (b - a));
}

/*
 * One run of raw pulse sums from an uncalibrated plug (app_meterCompute).
 * Ignored, and the stability reference dropped, unless calibration is armed
 * (appMeterCalibArmed). selLevel says whether cf1Sum is the current or the
 * voltage sum. Once the power sum is stable (within MAX_CF_DRIFT of the
 * previous run) the three divisors are computed from the reference load. If
 * all three are at least 1.0 they are installed in appMeterCalib, calibration
 * is disarmed, the stability reference is dropped and app_meterLimitCheck is
 * scheduled VERIFY_DELAY_MS later. Sums at or below MIN_CF_SUM, or a zero
 * cf1Sum, are ignored.
 */
void app_meterReportRaw(u16 cfSum, u16 cf1Sum, u8 selLevel)
{
	float currentDiv;
	float voltageDiv;
	float powerDiv;
	float refVoltage;
	float refPower;
	u16 currentMul;
	u16 voltageMul;
	u16 powerMul;
	u16 cf1Voltage;
	u16 prevCfSum;

	/* Not armed: forget the previous run too, so an armed calibration starts
	 * from two runs taken after the arming. */
	if(!appMeterCalibArmed){
		appMeterCalibSamples.cfSum = 0;
		return;
	}

	if(cfSum <= MIN_CF_SUM){
		return;
	}
	if(cf1Sum == 0){
		return;
	}

	if(selLevel == 0){
		appMeterCalibSamples.cf1SumCurrent = cf1Sum;
	}else{
		appMeterCalibSamples.cf1SumVoltage = cf1Sum;
	}

	prevCfSum = appMeterCalibSamples.cfSum;
	if(prevCfSum == 0 || absDiffU8(prevCfSum, cfSum) > MAX_CF_DRIFT){
		appMeterCalibSamples.cfSum = cfSum;
		return;
	}

	/* Every field is read before any of the tests. That is not tidiness: the
	 * firmware holds all of them across the three divisions, which is what
	 * makes it save four high registers and spill one. Reading them where
	 * they are used instead leaves GCC with less to keep and the prologue
	 * comes out shorter. */
	currentMul = appMeterLimits.currentMul;
	/* The (u32) is load-bearing: two u16 multiplied promote to int, and the
	 * firmware converts with __floatunsisf, the unsigned helper. */
	currentDiv = (float)(u32)(appMeterCalibSamples.cf1SumCurrent * currentMul) /
	             appMeterLimits.refCurrent;

	cf1Voltage = appMeterCalibSamples.cf1SumVoltage;
	voltageMul = appMeterLimits.voltageMul;
	refVoltage = appMeterLimits.refVoltage;
	powerMul = appMeterLimits.powerMul;
	refPower = appMeterLimits.refPower;

	if(currentDiv < 1.0f){
		return;
	}

	voltageDiv = (float)(u32)(cf1Voltage * voltageMul) / refVoltage;
	if(voltageDiv < 1.0f){
		return;
	}

	powerDiv = (float)(u32)(prevCfSum * powerMul) / refPower;
	if(powerDiv < 1.0f){
		return;
	}

	appMeterCalib.powerMul = powerMul;
	appMeterCalib.currentMul = currentMul;
	appMeterCalib.voltageMul = voltageMul;
	appMeterCalib.powerDiv = powerDiv;
	appMeterCalib.currentDiv = currentDiv;
	appMeterCalib.voltageDiv = voltageDiv;

	/* One derivation per arming, and the next arming starts from fresh runs. */
	appMeterCalibArmed = 0;
	appMeterCalibSamples.cfSum = 0;

	app_userTimerAddOneShot((s32 (*)(void))app_meterLimitCheck,
	                        VERIFY_DELAY_MS);
}
