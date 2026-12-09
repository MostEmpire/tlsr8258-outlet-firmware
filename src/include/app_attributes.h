/* Complete application-owned ZCL storage, reconstructed from attribute tables
 * and their original SRAM initializers. Types remain packed by the target flags.
 * Object alignment is stated by each consumer: the original calibration code
 * has byte accesses where the Basic setters have aligned halfword accesses. */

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
#ifndef APP_ATTRIBUTES_H
#define APP_ATTRIBUTES_H
#include "fw.h"

typedef struct {
	u8 zclVersion;                 /* +0, 0x0000 */
	u8 appVersion;                 /* +1, 0x0001 */
	u8 stackVersion;               /* +2, 0x0002 */
	u8 hwVersion;                  /* +3, 0x0003 */
	u8 manuName[24];               /* +4, 0x0004, ZCL length-prefixed string */
	u8 modelId[24];                /* +28, 0x0005 */
	u8 swBuildId[24];              /* +52, 0x4000 */
	u8 powerSource;                /* +76, 0x0007 */
	u8 deviceEnable;               /* +77, 0x0012 */
} appBasicAttrs_t;

typedef struct {
	u16 rmsVoltage;                /* +0, 0x0505, volts */
	u16 rmsCurrent;                /* +2, 0x0508, milliamps */
	s16 activePower;               /* +4, 0x050b, INT16, watts */
	u16 acVoltageMultiplier;       /* +6, 0x0600 */
	u16 acVoltageDivisor;          /* +8, 0x0601 */
	u16 acCurrentMultiplier;       /* +10, 0x0602 */
	u16 acCurrentDivisor;          /* +12, 0x0603 */
	u16 acPowerMultiplier;         /* +14, 0x0604 */
	u16 acPowerDivisor;            /* +16, 0x0605 */
	s16 acVoltageOverload;         /* +18, 0x0801 */
	s16 acCurrentOverload;         /* +20, 0x0802 */
	s16 acActivePowerOverload;     /* +22, 0x0803 */
} appElecAttrs_t;

typedef struct {
	u16 onTime;                    /* +0, 0x4001 */
	u16 offWaitTime;               /* +2, 0x4002 */
	u8 startUpOnOff;               /* +4, 0x4003 */
	u8 powerOnBehavior;            /* +5, 0x8002 */
	u8 indicatorMode;              /* +6, 0x8001 */
	u8 childLock;                  /* +7, 0x8000: inhibits local toggle */
	u8 onOff;                      /* +8, 0x0000 */
	u8 globalSceneControl;         /* +9, 0x4000 */
} appOnOffAttrs_t;

/* Scene attribute order follows the original SRAM layout, including the
 * name-support byte before scene-valid rather than attribute-ID order. */
typedef struct {
	u8 sceneCount;                /* +0, 0x0000 */
	u8 currentScene;              /* +1, 0x0001 */
	u8 nameSupport;               /* +2, 0x0004 */
	u8 sceneValid;                /* +3, 0x0003 */
	u16 currentGroup;             /* +4, 0x0002 */
} appSceneAttrs_t;

typedef struct {
	u8 length;
	u8 payload[15];
} appCountdownEcho_t;

typedef struct {
	u8 length;
	u8 payload[63];
} appTuyaEcho_t;

/* One backing object is required by the original base-relative accesses.
 * A 64-byte schedule echo overwrites alternating.length; a 64-byte alternating
 * echo overwrites srcEndpoint. Countdown copies can spill into schedule too.
 * These observed firmware effects are preserved, not capped to payload size.
 * The report builders' historical +407 end comparison lies outside this
 * normal storage region; their unchecked traversal is retained separately. */
typedef struct {
	u32 localTime;                /* +0 */
	appCountdownEcho_t countdown; /* +4 */
	appTuyaEcho_t schedule;       /* +20, attribute 0xd001 */
	appTuyaEcho_t alternating;    /* +84, attribute 0xd002 */
	u8 srcEndpoint;               /* +148 */
} appTimeTuyaStorage_t;

/* Overlapping attribute read: the UINT48 total includes status/unit. The
 * application increments only the low u32 total and the timer updates
 * onTimeTicks. Multiplier and Divisor have their own storage below. */
typedef struct {
	u32 currentSummationDelivered; /* +0, low word updated/persisted by app */
	u8 status;                    /* +4 */
	u8 unitOfMeasure;             /* +5 */
	u8 summationFormatting;       /* +6 */
	u8 meteringDeviceType;        /* +7, 0x0306: 0, electric metering */
	u16 onTimeTicks;              /* +8, private On/Off timer counter */
} appMeteringAttrs_t;

/* Deliberately no alignment promise here; aligned consumers redeclare the same
 * complete type with their established per-object alignment attributes. */
extern appBasicAttrs_t appBasicAttrs;
extern appElecAttrs_t appElecAttrs;
extern appOnOffAttrs_t appOnOffAttrs;
extern appSceneAttrs_t appSceneAttrs;
extern u16 zclIdentify_identify_time;
extern u8 zclGroup_group_name_support;
extern appTimeTuyaStorage_t appTimeTuyaStorage __attribute__((aligned(4)));
extern appMeteringAttrs_t appMeteringAttrs __attribute__((aligned(4)));
/* Metering 0x0301 Multiplier and 0x0302 Divisor, UINT24 each: the low three
 * bytes of these flash constants are the attribute values (app_zcl_data.c). */
extern const u32 appMeteringMultiplier;
extern const u32 appMeteringDivisor;
#define zclTime_local_time (appTimeTuyaStorage.localTime)
#define zclMetering_current_summation_deliverd (appMeteringAttrs.currentSummationDelivered)
#define tuyaCluster_attr_d001 ((u8 *)&appTimeTuyaStorage.schedule)
#define tuyaCluster_attr_d002 ((u8 *)&appTimeTuyaStorage.alternating)
extern u16 appOnOffOnTimeTicks __attribute__((aligned(4)));
extern u16 appOnOffOffWaitTicks __attribute__((aligned(4)));
extern void *appOnOffTimedOffTimer __attribute__((aligned(4)));

#endif
