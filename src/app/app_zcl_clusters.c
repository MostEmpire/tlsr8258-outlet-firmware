/*
 * app_zcl_clusters.c -- the endpoint's ZCL tables.
 *
 * Two levels. zclClusterList names the nine clusters this endpoint implements
 * as servers, and each entry points at that cluster's attribute table; every
 * attribute table ends with the global ClusterRevision attribute, which all
 * nine share a single constant for.
 *
 * The access byte and appDefaultReportCfg agree exactly: every attribute whose
 * access has the reportable bit set is one of the twelve entries in the default
 * reporting table, and no other attribute is. The two tables were decoded
 * independently, so that agreement is what confirms both.
 *
 * The attribute data pointers are all into SRAM, and the names are the ones the
 * reconstruction already carries for those addresses. All application entries
 * now address source-owned objects or their shared members, including the
 * overlapping Metering and Time/Tuya views.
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
/* Opt out of one shared declaration this unit makes for itself; must precede every #include. */
#define APP_SCENECB_UNTYPED   /* app_sceneCb is declared below, not by app_zcl.h */
#include "fw.h"
#include "sdk_zcl_clusters.h"
#include "app_onoff.h"
#include "app_zcl.h"
#include "zcl_lib.h"
#include "app_zcl_tables.h"
#include "app_attributes.h"
#include "app_meter.h"
#include "sdk_zcl.h"
#include "sdk_zcl_const.h"

#define ACCESS_CONTROL_READ          0x01
#define ACCESS_CONTROL_WRITE         0x02
#define ACCESS_CONTROL_REPORTABLE    0x04

/* No entry is manufacturer-specific (MANUFACTURER_CODE_NONE, sdk_zcl.h); the
 * private clusters are private by id. */


/* DELIBERATE per-unit declaration: void* where app_scene.c defines a
 * zclIncomingAddrInfo_t*, the shape of the cluster_forAppCb_t it is stored
 * as. The vendor units disagreed the same way and verify.py EXPECTED_PROTOS
 * records it, so it stays here rather than coming from app_zcl.h. */
u8 app_sceneCb(void *pAddrInfo, u8 cmdId, void *cmdPayload);

const zclAttrInfo_t basicAttrTbl[] __attribute__((aligned(4))) = {
	{ 0x0000, ZCL_DATA_TYPE_UINT8, ACCESS_CONTROL_READ,
	  (u8 *)&appBasicAttrs.zclVersion },
	{ 0x0001, ZCL_DATA_TYPE_UINT8, ACCESS_CONTROL_READ,
	  (u8 *)&appBasicAttrs.appVersion },
	{ 0x0002, ZCL_DATA_TYPE_UINT8, ACCESS_CONTROL_READ,
	  (u8 *)&appBasicAttrs.stackVersion },
	{ 0x0003, ZCL_DATA_TYPE_UINT8, ACCESS_CONTROL_READ,
	  (u8 *)&appBasicAttrs.hwVersion },
	{ 0x0004, ZCL_DATA_TYPE_CHAR_STR, ACCESS_CONTROL_READ,
	  (u8 *)&appBasicAttrs.manuName },
	{ 0x0005, ZCL_DATA_TYPE_CHAR_STR, ACCESS_CONTROL_READ,
	  (u8 *)&appBasicAttrs.modelId },
	{ 0x0007, ZCL_DATA_TYPE_ENUM8, ACCESS_CONTROL_READ,
	  (u8 *)&appBasicAttrs.powerSource },
	{ 0x0012, ZCL_DATA_TYPE_BOOLEAN, ACCESS_CONTROL_READ | ACCESS_CONTROL_WRITE,
	  (u8 *)&appBasicAttrs.deviceEnable },
	{ 0x4000, ZCL_DATA_TYPE_CHAR_STR, ACCESS_CONTROL_READ,
	  (u8 *)&appBasicAttrs.swBuildId },
	{ 0xfffd, ZCL_DATA_TYPE_UINT16, ACCESS_CONTROL_READ,
	  (u8 *)&zcl_attr_global_clusterRevision },
};

const zclAttrInfo_t identifyAttrTbl[] __attribute__((aligned(4))) = {
	{ 0x0000, ZCL_DATA_TYPE_UINT16, ACCESS_CONTROL_READ | ACCESS_CONTROL_WRITE,
	  (u8 *)&zclIdentify_identify_time },
	{ 0xfffd, ZCL_DATA_TYPE_UINT16, ACCESS_CONTROL_READ,
	  (u8 *)&zcl_attr_global_clusterRevision },
};

const zclAttrInfo_t groupsAttrTbl[] __attribute__((aligned(4))) = {
	{ 0x0000, ZCL_DATA_TYPE_BITMAP8, ACCESS_CONTROL_READ,
	  (u8 *)&zclGroup_group_name_support },
	{ 0xfffd, ZCL_DATA_TYPE_UINT16, ACCESS_CONTROL_READ,
	  (u8 *)&zcl_attr_global_clusterRevision },
};

const zclAttrInfo_t scenesAttrTbl[] __attribute__((aligned(4))) = {
	{ 0x0000, ZCL_DATA_TYPE_UINT8, ACCESS_CONTROL_READ,
	  (u8 *)&appSceneAttrs.sceneCount },
	{ 0x0001, ZCL_DATA_TYPE_UINT8, ACCESS_CONTROL_READ,
	  (u8 *)&appSceneAttrs.currentScene },
	{ 0x0002, ZCL_DATA_TYPE_UINT16, ACCESS_CONTROL_READ,
	  (u8 *)&appSceneAttrs.currentGroup },
	{ 0x0003, ZCL_DATA_TYPE_BOOLEAN, ACCESS_CONTROL_READ,
	  (u8 *)&appSceneAttrs.sceneValid },
	{ 0x0004, ZCL_DATA_TYPE_BITMAP8, ACCESS_CONTROL_READ,
	  (u8 *)&appSceneAttrs.nameSupport },
	{ 0xfffd, ZCL_DATA_TYPE_UINT16, ACCESS_CONTROL_READ,
	  (u8 *)&zcl_attr_global_clusterRevision },
};

const zclAttrInfo_t onOffAttrTbl[] __attribute__((aligned(4))) = {
	{ 0x0000, ZCL_DATA_TYPE_BOOLEAN, ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appOnOffAttrs.onOff },
	{ 0x4000, ZCL_DATA_TYPE_BOOLEAN, ACCESS_CONTROL_READ,
	  (u8 *)&appOnOffAttrs.globalSceneControl },
	{ 0x4001, ZCL_DATA_TYPE_UINT16, ACCESS_CONTROL_READ | ACCESS_CONTROL_WRITE | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appOnOffAttrs.onTime },
	{ 0x4002, ZCL_DATA_TYPE_UINT16, ACCESS_CONTROL_READ | ACCESS_CONTROL_WRITE | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appOnOffAttrs.offWaitTime },
	{ 0x4003, ZCL_DATA_TYPE_ENUM8, ACCESS_CONTROL_READ | ACCESS_CONTROL_WRITE,
	  (u8 *)&appOnOffAttrs.startUpOnOff },
	{ 0x8000, ZCL_DATA_TYPE_BOOLEAN, ACCESS_CONTROL_READ | ACCESS_CONTROL_WRITE | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appOnOffAttrs.childLock },
	{ 0x8001, ZCL_DATA_TYPE_ENUM8, ACCESS_CONTROL_READ | ACCESS_CONTROL_WRITE | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appOnOffAttrs.indicatorMode },
	{ 0x8002, ZCL_DATA_TYPE_ENUM8, ACCESS_CONTROL_READ | ACCESS_CONTROL_WRITE | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appOnOffAttrs.powerOnBehavior },
	{ 0xfffd, ZCL_DATA_TYPE_UINT16, ACCESS_CONTROL_READ,
	  (u8 *)&zcl_attr_global_clusterRevision },
};

/*
 * CurrentSummationDelivered counts 10 Wh, and UnitOfMeasure (0, kWh),
 * Multiplier (1) and Divisor (100) say so. InstantaneousDemand (0x0400) is not
 * offered; the instantaneous power is 0x0B04 ActivePower.
 */
const zclAttrInfo_t meteringAttrTbl[] __attribute__((aligned(4))) = {
	{ 0x0000, ZCL_DATA_TYPE_UINT48, ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appMeteringAttrs.currentSummationDelivered },
	{ 0x0200, ZCL_DATA_TYPE_BITMAP8, ACCESS_CONTROL_READ,
	  (u8 *)&appMeteringAttrs.status },
	{ 0x0300, ZCL_DATA_TYPE_ENUM8, ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appMeteringAttrs.unitOfMeasure },
	{ 0x0301, ZCL_DATA_TYPE_UINT24, ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appMeteringMultiplier },
	{ 0x0302, ZCL_DATA_TYPE_UINT24, ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appMeteringDivisor },
	{ 0x0303, ZCL_DATA_TYPE_BITMAP8, ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appMeteringAttrs.summationFormatting },
	{ 0x0306, ZCL_DATA_TYPE_BITMAP8, ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appMeteringAttrs.meteringDeviceType },
	{ 0xfffd, ZCL_DATA_TYPE_UINT16, ACCESS_CONTROL_READ,
	  (u8 *)&zcl_attr_global_clusterRevision },
};

/*
 * Voltage, current and power are in V, mA and W; the multiplier/divisor pairs
 * (app_attribute_data.c) state exactly that. ActivePower is INT16 as the ZCL
 * defines it, so a Configure Reporting naming INT16 is accepted.
 *
 * 0xF000 is private: writing 1 arms the meter's self-calibration, which only
 * runs on a plug with no stored calibration (app_meter_calibrate.c). It reads
 * back 1 until a calibration has been derived, then 0.
 */
const zclAttrInfo_t electricalMeasureAttrTbl[] __attribute__((aligned(4))) = {
	{ 0x0505, ZCL_DATA_TYPE_UINT16, ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appElecAttrs.rmsVoltage },
	{ 0x0508, ZCL_DATA_TYPE_UINT16, ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appElecAttrs.rmsCurrent },
	{ 0x050b, ZCL_DATA_TYPE_INT16, ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appElecAttrs.activePower },
	{ 0x0600, ZCL_DATA_TYPE_UINT16, ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appElecAttrs.acVoltageMultiplier },
	{ 0x0601, ZCL_DATA_TYPE_UINT16, ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appElecAttrs.acVoltageDivisor },
	{ 0x0602, ZCL_DATA_TYPE_UINT16, ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appElecAttrs.acCurrentMultiplier },
	{ 0x0603, ZCL_DATA_TYPE_UINT16, ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appElecAttrs.acCurrentDivisor },
	{ 0x0604, ZCL_DATA_TYPE_UINT16, ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appElecAttrs.acPowerMultiplier },
	{ 0x0605, ZCL_DATA_TYPE_UINT16, ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appElecAttrs.acPowerDivisor },
	{ 0x0801, ZCL_DATA_TYPE_INT16, ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appElecAttrs.acVoltageOverload },
	{ 0x0802, ZCL_DATA_TYPE_INT16, ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appElecAttrs.acCurrentOverload },
	{ 0x0803, ZCL_DATA_TYPE_INT16, ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE,
	  (u8 *)&appElecAttrs.acActivePowerOverload },
	{ 0xf000, ZCL_DATA_TYPE_UINT8, ACCESS_CONTROL_READ | ACCESS_CONTROL_WRITE,
	  &appMeterCalibArmed },
	{ 0xfffd, ZCL_DATA_TYPE_UINT16, ACCESS_CONTROL_READ,
	  (u8 *)&zcl_attr_global_clusterRevision },
};

const zclAttrInfo_t timeAttrTbl[] __attribute__((aligned(4))) = {
	{ 0x0007, ZCL_DATA_TYPE_UINT32, ACCESS_CONTROL_READ,
	  (u8 *)&zclTime_local_time },
	{ 0xfffd, ZCL_DATA_TYPE_UINT16, ACCESS_CONTROL_READ,
	  (u8 *)&zcl_attr_global_clusterRevision },
};

/*
 * The schedule and alternating attributes are stored as a length byte followed
 * by that many bytes (appTuyaEcho_t), which is the encoding of an octet string;
 * the ZCL array encoding (element type, two-byte count, elements) is not what
 * they hold, so they are typed as octet strings.
 */
#ifndef ZCL_DATA_TYPE_OCTET_STR
#define ZCL_DATA_TYPE_OCTET_STR  0x41   /* zigbee/zcl/zcl_const.h */
#endif

const zclAttrInfo_t tuyaAttrTbl[] __attribute__((aligned(4))) = {
	{ 0xd001, ZCL_DATA_TYPE_OCTET_STR, ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE,
	  tuyaCluster_attr_d001 },
	{ 0xd002, ZCL_DATA_TYPE_OCTET_STR, ACCESS_CONTROL_READ | ACCESS_CONTROL_REPORTABLE,
	  tuyaCluster_attr_d002 },
	{ 0xfffd, ZCL_DATA_TYPE_UINT16, ACCESS_CONTROL_READ,
	  (u8 *)&zcl_attr_global_clusterRevision },
};

const zcl_specClusterInfo_t zclClusterList[] __attribute__((aligned(4))) = {
	/* Basic */
	{ 0x0000, MANUFACTURER_CODE_NONE, 10, basicAttrTbl,
	  zcl_basic_register, app_basicCb },
	/* Identify */
	{ 0x0003, MANUFACTURER_CODE_NONE, 2, identifyAttrTbl,
	  zcl_identify_register, app_identifyCb },
	/* Groups */
	{ 0x0004, MANUFACTURER_CODE_NONE, 2, groupsAttrTbl,
	  zcl_group_register, 0 },
	/* Scenes */
	{ 0x0005, MANUFACTURER_CODE_NONE, 6, scenesAttrTbl,
	  zcl_scene_register, app_sceneCb },
	/* On/Off */
	{ 0x0006, MANUFACTURER_CODE_NONE, 9, onOffAttrTbl,
	  zcl_onOff_register, app_onOffCb },
	/* Metering */
	{ 0x0702, MANUFACTURER_CODE_NONE, 8, meteringAttrTbl,
	  zcl_metering_register, 0 },
	/* Electrical measurement */
	{ 0x0b04, MANUFACTURER_CODE_NONE, 14, electricalMeasureAttrTbl,
	  zcl_electricalMeasure_register, 0 },
	/* Time */
	{ 0x000a, MANUFACTURER_CODE_NONE, 2, timeAttrTbl,
	  zcl_time_register, 0 },
	/* Tuya private */
	{ 0xe000, MANUFACTURER_CODE_NONE, 3, tuyaAttrTbl,
	  tuyaCluster_register, 0 },
};
