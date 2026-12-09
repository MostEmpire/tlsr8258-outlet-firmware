/* Metering state reconstructed from sampling, calibration, and NV accesses.
 * These types carry no alignment promise; consumers retain their original
 * per-object alignment declarations. The NV calibration record is 24 bytes. */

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
#ifndef APP_METER_H
#define APP_METER_H
#include "fw.h"

#define METER_SAMPLES 10

/*
 * app_meter_calib.c and app_meter_clear.c: how far a measurement may stray
 * from the reference load before it is rejected (watts, milliamps, volts), and
 * the LED acknowledgement either outcome gets. Each difference is narrowed to
 * an *unsigned* byte and compared with `jhi', an unsigned branch -- the
 * narrowing is lsl 24 / tshftrs 24, and tshftrs is LSR, the arithmetic shift
 * being `tasrs' -- so the tolerances are unsigned to match.
 */
#define TOL_POWER    9u
#define TOL_CURRENT  29u
#define TOL_VOLTAGE  4u

#define BLINK_COUNT  3
#define BLINK_MS     300

typedef void (*appMeterResultCb_t)(u16 power, u16 cf1Value, u8 selLevel);

typedef struct {
	float currentDiv;              /* +0 CF1 current conversion divisor */
	float voltageDiv;              /* +4 voltage divisor; <1 means uncalibrated */
	float powerDiv;                /* +8 CF conversion divisor */
	u16 currentMul;                /* +12 */
	u16 voltageMul;                /* +14 */
	u16 powerMul;                  /* +16 */
	u16 voltageMax;                /* +18 upper trip threshold */
	u16 voltageMin;                /* +20 lower trip threshold */
	u16 currentMax;                /* +22 upper trip threshold */
} appMeterCalib_t;

typedef struct {
	float refPower;                /* +0 reference load, watts */
	float refCurrent;              /* +4 reference load, milliamps */
	float refVoltage;              /* +8 reference load, volts */
	u16 powerMul;                  /* +12 multipliers installed during calibration */
	u16 currentMul;                /* +14 */
	u16 voltageMul;                /* +16 */
} appMeterLimits_t;

typedef struct {
	appMeterResultCb_t resultCb;    /* +0 consumer of a complete sample run */
	u16 cfCounts[METER_SAMPLES];    /* +4 power pulses in ten 100 ms windows */
	u16 cf1Counts[METER_SAMPLES];   /* +24 voltage/current pulses */
	u16 cfPulses;                  /* +44 current window counters */
	u16 cf1Pulses;                 /* +46 */
	u8 sampleIdx;                  /* +48 window index */
	u8 selLevel;                   /* +49 which measurement CF1 represents */
} appMeterSamples_t;

typedef struct {
	u16 cfSum;                     /* +0 prior power sum, used for stability check */
	u16 cf1SumCurrent;             /* +2 most recent current run */
	u16 cf1SumVoltage;             /* +4 most recent voltage run */
} appMeterCalibSamples_t;

extern appMeterCalib_t appMeterCalib;
extern appMeterLimits_t appMeterLimits;
extern appMeterSamples_t appMeterSamples;
extern appMeterCalibSamples_t appMeterCalibSamples;
extern u32 appEnergyAccumWs;
/* Nonzero while self-calibration is armed: 0x0B04 attribute 0xF000, written by
 * a ZCL Write Attributes and cleared once a calibration is derived. */
extern u8 appMeterCalibArmed;

/* app_meter_sample.c */
void app_meterInit(appMeterResultCb_t cb);
u8   app_meterIsUncalibrated(void);
u8   app_meterTripCheck(u8 isVoltage, u32 value, u32 cf1Sum);
s32  app_meterSampleTimerCb(void *arg);
s32  app_meterCompute(void *arg);           /* swTimerTab callback */

/* app_meter_report.c: the appMeterResultCb_t app_hwInit installs. */
void app_meterResult(u16 power, u16 cf1Value, u8 selLevel);

/* app_meter.c */
void app_energyAccumulate(u32 deltaWs);

/* app_meter_calibrate.c */
void app_meterReportRaw(u16 cfSum, u16 cf1Sum, u8 selLevel);

/* app_meter_calib.c */
s32  app_meterLimitCheck(void *arg);

/* app_meter_clear.c */
void app_clearMeasurements(void);

/* app_meter_util.c */
void app_meterCalibInvalidate(void);

#endif
