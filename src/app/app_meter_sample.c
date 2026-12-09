/*
 * app_meter_sample.c -- capturing pulses from the energy-metering front end.
 *
 * The measurement chip reports by pulse frequency on two pins, and a third pin
 * selects what the second of them is measuring. That is the HLW8012 / BL0937
 * arrangement, and it is what the pin use here says: CF on PB4 counts active
 * power, CF1 on PB5 counts either current or voltage, and SEL on PD3 chooses
 * between the two. The interrupts do nothing but count; a hardware timer closes
 * a 100 ms window ten times, and the ten windows are then handed to
 * app_meterCompute as one second of measurement.
 *
 * SEL alternates. app_meterSampleStart inverts the stored level at the start of
 * each run, so consecutive seconds measure the two quantities in turn, and the
 * level travels with the results so the consumer knows which one it is holding.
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
#include "app_hal.h"
#include "app_onoff.h"
#include "app_meter.h"
#include "app_attributes.h"
#include "app_timers.h"
#include "drv_callbacks.h"  /* irq_callback, timerCb_t, ev_poll_callback_t */

#define METER_WINDOW_US   100000    /* one window */
#define METER_REARM_MS    10        /* delay before the next run */

#define RISING_EDGE       0         /* drv_gpio.h */

/*
 * The two u16 the callback is handed come straight out of app_meterCompute:
 * the first is scaled from the CF sum and the second from the CF1 sum, and
 * selLevel says which quantity the second one is.
 */

extern appMeterSamples_t appMeterSamples __attribute__((aligned(4)));

/*
 * The calibration block. What each field is comes from app_meterCompute: the
 * CF1 sum is scaled by one multiplier/divisor pair when SEL is low and another
 * when it is high, and each pair has its own limits, so the two pairs are
 * current and voltage. The CF sum has the third pair and no limit, which is
 * power. voltageDiv doubles as the "has this been calibrated" marker -- below
 * 1.0 the whole scaling is skipped and raw counts are reported instead.
 *
 * appMeterLimits, the reference load the factory check compares against, is the
 * next 18 bytes: three floats followed by three calibration multipliers.
 */

extern appMeterCalib_t appMeterCalib __attribute__((aligned(4))); /* alignment view: this unit sees it 4-aligned */

extern appOnOffAttrs_t appOnOffAttrs __attribute__((aligned(4)));

/* Anything this small is treated as nothing at all. */
#define METER_CURRENT_FLOOR  14

/* Below this many volts there is no mains to protect anything from: such a
 * reading never trips the undervoltage protection (a real brownout, at the
 * voltageMin limit of 75 V or above it, still does). */
#define METER_VOLTAGE_FLOOR  20


/* Both interrupts are leaves: they count and return, nothing else. */
void app_meterCfIrq(void)
{
	appMeterSamples.cfPulses++;
}

/* CF1 pulse: current or voltage, whichever SEL selects. */
void app_meterCf1Irq(void)
{
	appMeterSamples.cf1Pulses++;
}

/*
 * Begin a run. SEL is flipped here rather than when the pin is driven, so the
 * level recorded with the results is the one the *next* run will measure.
 */
void app_meterSampleStart(void)
{
	app_hwTimerStart(METER_WINDOW_US, app_meterSampleTimerCb);

	appMeterSamples.sampleIdx = 0;
	appMeterSamples.selLevel = !appMeterSamples.selLevel;
	appMeterSamples.cf1Pulses = 0;
	appMeterSamples.cfPulses = 0;
}

/*
 * Close one 100 ms window. Returning 0 leaves the hardware timer running; after
 * the tenth window it is stopped explicitly, SEL is driven to the opposite of
 * the level just measured, and a short software timer schedules the next run.
 */
s32 app_meterSampleTimerCb(void *arg)
{
	u8 i = appMeterSamples.sampleIdx;

	appMeterSamples.cfCounts[i] = appMeterSamples.cfPulses;
	appMeterSamples.cf1Counts[i] = appMeterSamples.cf1Pulses;
	appMeterSamples.cf1Pulses = 0;
	appMeterSamples.cfPulses = 0;

	i++;
	appMeterSamples.sampleIdx = i;
	if(i != METER_SAMPLES){
		return 0;
	}

	app_hwTimerStop();
	app_gpioWrite(METER_SEL_PIN, !appMeterSamples.selLevel);
	swTimerStart(&appMeterTimer, METER_REARM_MS);
	return -1;
}

/*
 * Wire up the front end and start counting. Both pins interrupt on the rising
 * edge; CF1 uses the risc0 interrupt because the ordinary one is already spoken
 * for by CF.
 */
void app_meterInit(appMeterResultCb_t cb)
{
	appMeterSamples.resultCb = cb;
	appMeterSamples.selLevel = 0;
	appMeterSamples.cf1Pulses = 0;
	appMeterSamples.cfPulses = 0;

	app_gpioWrite(METER_SEL_PIN, 0);
	app_gpioIrqSetup(METER_CF_PIN, RISING_EDGE, app_meterCfIrq);
	app_gpioIrqRisc0Setup(METER_CF1_PIN, RISING_EDGE, app_meterCf1Irq);
	app_hwTimerStart(METER_WINDOW_US, app_meterSampleTimerCb);
}

/*
 * Should this measurement switch the output off? Only while it is on: once
 * tripped the output stays off until something switches it on again, rather
 * than being switched off (and reported) again on every run while the reading
 * stays out of limits. Current trips at or above currentMax. Voltage trips
 * outside (voltageMin, voltageMax), except below METER_VOLTAGE_FLOOR: a
 * reading that low is no measurement (no mains on the meter, as on a bench
 * supply, or a dead front end), not an undervoltage. The test is on the
 * computed volts rather than on CF1 pulses being present, because an
 * unpowered meter still produces the odd noise pulse, which scales to 0 V.
 */
u8 app_meterTripCheck(u8 isVoltage, u32 value, u32 cf1Sum)
{
	if(!appOnOffAttrs.onOff){
		return 0;
	}

	if(!isVoltage){
		return value >= appMeterCalib.currentMax;
	}

	if(cf1Sum == 0 || value < METER_VOLTAGE_FLOOR){
		return 0;
	}
	return value >= appMeterCalib.voltageMax || value <= appMeterCalib.voltageMin;
}

/*
 * Turn one second of windows into a measurement.
 *
 * The ten windows are summed, the CF1 sum is scaled according to what SEL was
 * selecting, and the result is checked against that quantity's limits -- above
 * the current maximum, or outside the voltage window, switches the output off
 * (see app_meterTripCheck).
 * The CF sum always becomes power. Whatever happens, the next run is started
 * and -1 stops the software timer that got us here.
 */
s32 app_meterCompute(void *arg)
{
	u32 cfSum = 0;
	u32 cf1Sum = 0;
	u32 value;
	u32 power;
	u16 powerMul;
	float powerDiv;
	appMeterResultCb_t cb;
	int i;

	for(i = 0; i < METER_SAMPLES; i++){
		cfSum += appMeterSamples.cfCounts[i];
		cf1Sum += appMeterSamples.cf1Counts[i];
	}

	if(appMeterCalib.voltageDiv < 1.0f){
		app_meterReportRaw((u16)cfSum, (u16)cf1Sum, appMeterSamples.selLevel);
		app_meterSampleStart();
		return -1;
	}

	if(appMeterSamples.selLevel == 0){
		value = (u32)((float)(appMeterCalib.currentMul * cf1Sum) /
		              appMeterCalib.currentDiv);
		if(app_meterTripCheck(0, value, cf1Sum)){
			app_onOffSet(0);
		}
		if(value <= METER_CURRENT_FLOOR){
			value = 0;
		}
	}else{
		value = (u32)((float)(appMeterCalib.voltageMul * cf1Sum) /
		              appMeterCalib.voltageDiv);
		if(app_meterTripCheck(1, value, cf1Sum)){
			app_onOffSet(0);
		}
	}

	/* Both calibration fields are read before the callback is fetched, and
	 * that order is visible in the output: the firmware takes them while the
	 * calibration base is still in a register and only then reloads it with
	 * the callback. Fetching the callback first costs fifteen bytes. */
	powerMul = appMeterCalib.powerMul;
	powerDiv = appMeterCalib.powerDiv;

	cb = appMeterSamples.resultCb;
	if(cb){
		power = (u32)((float)(powerMul * cfSum) / powerDiv);
		cb((u16)power, (u16)value, appMeterSamples.selLevel);
	}

	app_meterSampleStart();
	return -1;
}

/*
 * Has the plug been calibrated? The marker is voltageDiv: a real divisor is
 * well above one, and the factory leaves it at zero until the reference load
 * has been measured. app_meterCompute asks the same question inline; this exists
 * for the callers that only want the answer.
 */
u8 app_meterIsUncalibrated(void)
{
	return appMeterCalib.voltageDiv < 1.0f;
}

