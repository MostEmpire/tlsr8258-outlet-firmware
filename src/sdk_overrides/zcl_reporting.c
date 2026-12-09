/*
 * zcl_reporting.c -- the half of the SDK's zcl_reporting.c that this build
 * rewrote: the value-change test and the reporting timer.
 *
 * It is here rather than compiled from the SDK because the SDK's file no longer
 * describes it. The SDK gives each table entry two per-second counters,
 * minIntCnt and maxIntCnt, and ticks them once a second. This build has neither
 * field. In their place is a single u32 at entry +0, counting down in
 * *milliseconds*, and the tick subtracts however long has actually elapsed.
 * Half the SDK's file refers to fields that do not exist, so it will not even
 * compile against the real struct.
 *
 * What is here: reportableChangeValueChk and reportAttr, both byte-exact, and
 * the reporting tick, reportAttrTimerCb, with the functions that schedule
 * reports (see "How reports are timed" below).
 *
 * reportableChangeValueChk below is the SDK's text with one change, and it is
 * the SDK's text deliberately -- the firmware's copy is byte-identical to it
 * once the change is applied, so keeping it recognisable is worth more than
 * rewriting it. The change: the switch covers far more data types. The SDK
 * spans UINT8..INT32, so GCC builds a jump table over 0x20..0x2b and the range
 * check reads `(dataType - 32) <= 11'. The firmware's reads `(dataType - 8) <=
 * 41' -- a table over 0x08..0x31 -- and the 42 entries of that table, at
 * 0x2c79c, say exactly which of the *same* bodies each added type reuses:
 * data, boolean, bitmap and enum are folded onto the unsigned case of matching
 * width. No body changes, which is why 480 bytes of code came out identical
 * with only the two range-check immediates differing.
 */

/*
 * Copyright (c) 2021, Telink Semiconductor (Shanghai) Co., Ltd. ("TELINK")
 *   (the Telink Zigbee SDK, whose functions this file replaces)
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
 * The parts taken from the Telink Zigbee SDK are also available under the
 * Apache License, Version 2.0 (external/SDK/LICENSE.txt).
 *
 * SPDX-License-Identifier: LGPL-3.0-or-later
 */
#include "zcl_reporting_tab.h"
#include "sdk_string.h"
#include "sdk_drv_hw.h"
#include "sdk_zcl.h"
#include "sdk_zcl_const.h"
#include "sdk_aps.h"
#include "app_timers.h"
#include "zb_api_fns.h"

#define NULL    ((void *)0)
/* TRUE is fw.h's (!FALSE), proj/common/types.h's spelling, which is what
 * reportableChangeValueChk needs; see there. */
typedef s32 s24;          /* proj/common/types.h */
typedef u32 u24;

/* proj/common/utility.h */
#define BUILD_U16(lo, hi)         ( (unsigned short)((((hi) & 0x00FF) << 8) + ((lo) & 0x00FF)) )
#define BUILD_U24(b0, b1, b2)     ( (unsigned int)((((b2) & 0x000000FF) << 16) + (((b1) & 0x000000FF) << 8) + ((b0) & 0x000000FF)) )
#define BUILD_U32(b0, b1, b2, b3) ( (unsigned int)((((b3) & 0x000000FF) << 24) + (((b2) & 0x000000FF) << 16) + (((b1) & 0x000000FF) << 8) + ((b0) & 0x000000FF)) )
#define BUILD_S16(lo, hi)         ( (signed short)((((hi) & 0x00FF) << 8) + ((lo) & 0x00FF)) )
#define BUILD_S24(b0, b1, b2)     ( (signed int)((((b2) & 0x000000FF) << 16) + (((b1) & 0x000000FF) << 8) + ((b0) & 0x000000FF)) )
#define BUILD_S32(b0, b1, b2, b3) ( (signed int)((((b3) & 0x000000FF) << 24) + (((b2) & 0x000000FF) << 16) + (((b1) & 0x000000FF) << 8) + ((b0) & 0x000000FF)) )

/* zigbee/af/zb_af.h; reportAttr's stores are the offset evidence recorded
 * in af_types.h. */
#include "af_types.h"           /* epInfo_t */
#include "zcl_reporting.h"

#define ZCL_FRAME_SERVER_CLIENT_DIR  1

#define TL_SETSTRUCTCONTENT(s, v)  (memset((u8 *)&s, v, sizeof(s)))
#define ZCL_SEQ_NUM                (zcl_seqNum++)
#define zcl_sendReportCmd(a,b,c,d,e,f,g,h) 	(zcl_report((a), (b), (c), (d), ZCL_SEQ_NUM, MANUFACTURER_CODE_NONE, (e), (f), (g), (h)))


/*
 * TRUE if the attribute has moved by more than its reportable change:
 * |cur - prev| > change, compared in the attribute's own type. All three values
 * are little-endian byte arrays of the data type's width. Types without a case
 * here (floats, strings) never report a change, and the types wider than four
 * bytes (BITMAP40..64, UINT48) are compared on their low four bytes only.
 */
bool reportableChangeValueChk(u8 dataType, u8 *curValue, u8 *prevValue, u8 *reportableChange)
{
	bool needReport = FALSE;

	switch(dataType)
	{
		case ZCL_DATA_TYPE_DATA8: case ZCL_DATA_TYPE_BOOLEAN: case ZCL_DATA_TYPE_BITMAP8: case ZCL_DATA_TYPE_ENUM8:
		case ZCL_DATA_TYPE_UINT8:
			{
				u8 P = prevValue[0];
				u8 C = curValue[0];
				u8 R = reportableChange[0];
				if(P >= C){
					needReport = ((P - C) > R) ? TRUE : FALSE;
				}else{
					needReport = ((C - P) > R) ? TRUE : FALSE;
				}
			}
			break;
		case ZCL_DATA_TYPE_BITMAP16: case ZCL_DATA_TYPE_ENUM16:
		case ZCL_DATA_TYPE_UINT16:
			{
				u16 P = BUILD_U16(prevValue[0], prevValue[1]);
				u16 C = BUILD_U16(curValue[0], curValue[1]);
				u16 R = BUILD_U16(reportableChange[0], reportableChange[1]);

				if(P >= C){
					needReport = ((P - C) > R) ? TRUE : FALSE;
				}else{
					needReport = ((C - P) > R) ? TRUE : FALSE;
				}
			}
			break;
		case ZCL_DATA_TYPE_BITMAP24:
		case ZCL_DATA_TYPE_UINT24:
			{
				u24 P = BUILD_U24(prevValue[0], prevValue[1], prevValue[2]); // *((u24 *)prevValue);
				u24 C = BUILD_U24(curValue[0], curValue[1], curValue[2]); // *((u24 *)curValue);
				u24 R = BUILD_U24(reportableChange[0], reportableChange[1], reportableChange[2]); // *((u24 *)reportableChange);
				if(P >= C){
					needReport = ((P - C) > R) ? TRUE : FALSE;
				}else{
					needReport = ((C - P) > R) ? TRUE : FALSE;
				}
			}
			break;
		case ZCL_DATA_TYPE_BITMAP32: case ZCL_DATA_TYPE_BITMAP40: case ZCL_DATA_TYPE_BITMAP48:
		case ZCL_DATA_TYPE_BITMAP56: case ZCL_DATA_TYPE_BITMAP64: case ZCL_DATA_TYPE_UINT48:
		case ZCL_DATA_TYPE_UINT32:
			{
				u32 P = BUILD_U32(prevValue[0], prevValue[1], prevValue[2], prevValue[3]); // *((u32 *)prevValue);
				u32 C = BUILD_U32(curValue[0], curValue[1], curValue[2], curValue[3]); // *((u32 *)curValue);
				u32 R = BUILD_U32(reportableChange[0], reportableChange[1], reportableChange[2], reportableChange[3]); // *((u32 *)reportableChange);
				if(P >= C){
					needReport = ((P - C) > R) ? TRUE : FALSE;
				}else{
					needReport = ((C - P) > R) ? TRUE : FALSE;
				}
			}
			break;
		case ZCL_DATA_TYPE_INT8:
			{
				s8 P = (s8)prevValue[0];
				s8 C = (s8)curValue[0];
				s8 R = (s8)reportableChange[0];
				if(P >= C){
					needReport = ((P - C) > R) ? TRUE : FALSE;
				}else{
					needReport = ((C - P) > R) ? TRUE : FALSE;
				}
			}
			break;
		case ZCL_DATA_TYPE_INT16:
			{
				s16 P = BUILD_S16(prevValue[0], prevValue[1]);
				s16 C = BUILD_S16(curValue[0], curValue[1]);
				s16 R = BUILD_S16(reportableChange[0], reportableChange[1]);

				if(P >= C){
					needReport = ((P - C) > R) ? TRUE : FALSE;
				}else{
					needReport = ((C - P) > R) ? TRUE : FALSE;
				}
			}
			break;
		case ZCL_DATA_TYPE_INT24:
			{
				s24 P = BUILD_S24(prevValue[0], prevValue[1], prevValue[2]); // *((s24 *)prevValue);
				s24 C = BUILD_S24(curValue[0], curValue[1], curValue[2]); // *((s24 *)curValue);
				s24 R = BUILD_S24(reportableChange[0], reportableChange[1], reportableChange[2]); // *((s24 *)reportableChange);
				if(P >= C){
					needReport = ((P - C) > R) ? TRUE : FALSE;
				}else{
					needReport = ((C - P) > R) ? TRUE : FALSE;
				}
			}
			break;
		case ZCL_DATA_TYPE_INT32:
			{
				s32 P = BUILD_S32(prevValue[0], prevValue[1], prevValue[2], prevValue[3]); // *((s32 *)prevValue);
				s32 C = BUILD_S32(curValue[0], curValue[1], curValue[2], curValue[3]); // *((s32 *)curValue);
				s32 R = BUILD_S32(reportableChange[0], reportableChange[1], reportableChange[2], reportableChange[3]); // *((s32 *)reportableChange);
				if(P >= C){
					needReport = ((P - C) > R) ? TRUE : FALSE;
				}else{
					needReport = ((C - P) > R) ? TRUE : FALSE;
				}
			}
			break;
			/*
		case ZCL_DATA_TYPE_SINGLE_PREC:
			{
				float P = *((float *)prevValue);
				float C = *((float *)curValue);
				float R = *((float *)reportableChange);
				if(P >= C){
					needReport = ((P - C) > R) ? TRUE : FALSE;
				}else{
					needReport = ((C - P) > R) ? TRUE : FALSE;
				}
			}
			break;
		case ZCL_DATA_TYPE_DOUBLE_PREC:
			{
				double P = *((double *)prevValue);
				double C = *((double *)curValue);
				double R = *((double *)reportableChange);
				if(P >= C){
					needReport = ((P - C) > R) ? TRUE : FALSE;
				}else{
					needReport = ((C - P) > R) ? TRUE : FALSE;
				}
			}
			break;
			*/
		default:
			break;
	}

	return needReport;
}

/*********************************************************************
 * @fn      reportAttr
 *
 * @brief
 *
 * @param   pEntry
 *
 * @return	NULL
 */


/*
 * reportAttr -- send one attribute report.
 *
 * Three changes from the SDK, all visible at 0x7c64:
 *
 *  - dstEpInfo is zeroed *before* the binding lookup, not after.
 *  - the lookup no longer decides whether to report, only where to. The SDK
 *    returns when the attribute is bound nowhere; this build falls back to a
 *    fixed destination -- endpoint 1 at reportDstShortAddr, which is the
 *    coordinator -- so a plug reports whether or not anyone has bound it.
 *  - the zcl_getAttrSize and memcpy into pEntry->prevData are gone. prevData
 *    is therefore not refreshed here; whatever compares against it must do its
 *    own copy.
 */
void reportAttr(reportCfgInfo_t *pEntry)
{
	epInfo_t dstEpInfo;
	TL_SETSTRUCTCONTENT(dstEpInfo, 0);

	if(!zb_bindingTblSearched(pEntry->clusterID, pEntry->endPoint)){
		dstEpInfo.dstAddrMode = APS_SHORT_DSTADDR_WITHEP;
		dstEpInfo.dstEp = 1;
		dstEpInfo.dstAddr.shortAddr = reportDstShortAddr;
	}else{
		dstEpInfo.dstAddrMode = APS_DSTADDR_EP_NOTPRESETNT;
	}

	dstEpInfo.profileId = pEntry->profileID;

	zclAttrInfo_t *pAttrEntry = zcl_findAttribute(pEntry->endPoint, pEntry->clusterID, pEntry->attrID);
	if(!pAttrEntry){
		//should not happen.
		ZB_EXCEPTION_POST_AT(434, SYS_EXCEPTTION_ZB_ZCL_ENTRY);
		return;
	}

	zcl_sendReportCmd(pEntry->endPoint, &dstEpInfo,  TRUE, ZCL_FRAME_SERVER_CLIENT_DIR,
					  pEntry->clusterID, pAttrEntry->id, pAttrEntry->type, pAttrEntry->data);
}


/*
 * How reports are timed.
 *
 * Each entry in use has two deadlines, both counted down in milliseconds by
 * the reporting tick:
 *
 *   - the maximum-interval deadline, in the entry's own reportCntMs: when it
 *     reaches zero the attribute is reported whether or not it changed. It
 *     is reloaded after every report of the entry, so it measures the time
 *     since the last report and a change never moves it.
 *   - the change deadline, in reportDueMs[] beside the table, valid while
 *     reportPending[] is set: a change was seen and is reported when this
 *     reaches zero. It is set when the first unreported change is seen and
 *     left alone by later ones, so a value that keeps moving is still
 *     reported at the first deadline rather than being put off each time.
 *
 * A report of the entry, for either reason, clears the pending change and
 * reloads the maximum-interval deadline. As a change deadline is never
 * shorter than the minimum interval from the change, and a change after a
 * report starts a new one, reports caused by changes are at least the
 * minimum interval apart, and a value that keeps changing is reported at
 * least once per maximum interval.
 *
 * The two arrays are kept beside reportingTab, indexed like it, because the
 * table's 40-byte entries are also its NV record and keep their layout. The
 * entry's reportsLeft byte is not used.
 */
static u32 reportDueMs[ZCL_REPORTING_TABLE_NUM];
static u8  reportPending[ZCL_REPORTING_TABLE_NUM];

/* The poll period used when a change is first seen, and the random 0..100 ms
 * added to it (and to the minimum interval) for every attribute but On/Off. */
#define REPORT_TICK_MS             100
#define REPORT_TICK_JITTER_MS      100

/* The delay used instead after a group or broadcast command, or for an entry
 * just added: 50..500 ms on top of the minimum interval, so that devices
 * switched by one groupcast do not all answer at once. */
#define REPORT_GROUP_DELAY_MIN_MS  50
#define REPORT_GROUP_DELAY_SPAN_MS 451

/* The staggering of each entry's first report after joining: 2887..6981 ms. */
#define REPORT_START_JITTER_BASE   2886
#define REPORT_START_JITTER_MASK   0xfff

/* The maximum interval used when an entry's is zero: an hour. */
#define REPORT_MAX_INTERVAL_DFT_MS 3600000

/* The table index of an entry. */
static u8 reportEntryIdx(reportCfgInfo_t *pEntry)
{
	return (u8)(pEntry - reportingTab.reportCfgInfo);
}

/* An entry's maximum interval in milliseconds; zero stands for an hour. */
static u32 reportMaxIntervalMs(reportCfgInfo_t *pEntry)
{
	u32 ms = pEntry->maxInterval * 1000;

	if(ms == 0){
		ms = REPORT_MAX_INTERVAL_DFT_MS;
	}

	return ms;
}

/* TRUE for the On/Off attribute (cluster 0x0006, attribute 0x0000), whose
 * change is reported on the next main-loop pass rather than after a tick. */
static bool reportIsOnOff(reportCfgInfo_t *pEntry)
{
	return (pEntry->clusterID == 0x0006) && (pEntry->attrID == 0x0000);
}

/* Take elapsed milliseconds off every deadline in the table, clamped at zero. */
static void reportCountdownsTake(u32 elapsed)
{
	u8 i;

	for(i = 0; i < ZCL_REPORTING_TABLE_NUM; i++){
		reportCfgInfo_t *pEntry = &reportingTab.reportCfgInfo[i];

		if(!pEntry->used){
			continue;
		}

		if(pEntry->reportCntMs > elapsed){
			pEntry->reportCntMs -= elapsed;
		}else{
			pEntry->reportCntMs = 0;
		}

		if(reportPending[i]){
			if(reportDueMs[i] > elapsed){
				reportDueMs[i] -= elapsed;
			}else{
				reportDueMs[i] = 0;
			}
		}
	}
}

/* The nearest deadline in the table, or 0xFFFFFFFF when no entry is in use. */
static u32 reportNextMs(void)
{
	u32 next = 0xFFFFFFFF;
	u8 i;

	for(i = 0; i < ZCL_REPORTING_TABLE_NUM; i++){
		reportCfgInfo_t *pEntry = &reportingTab.reportCfgInfo[i];

		if(!pEntry->used){
			continue;
		}

		if(next > pEntry->reportCntMs){
			next = pEntry->reportCntMs;
		}
		if(reportPending[i] && (next > reportDueMs[i])){
			next = reportDueMs[i];
		}
	}

	return next;
}

/*
 * Bring the deadlines up to date before one is changed. The tick learns the
 * elapsed time from the timer's period, so the time a running timer has
 * already run is taken off the deadlines here, and the period shortened to
 * what is left, so that neither a restart of the timer nor the next tick
 * loses or counts it twice.
 */
static void reportCatchUp(void)
{
	if(swTimerIsRunning(&zclReportingTimer)){
		reportCountdownsTake(zclReportingTimer.interval - zclReportingTimer.remain);
		zclReportingTimer.interval = zclReportingTimer.remain;
	}
}

/* Make the reporting timer fire within ms, or sooner if a deadline is nearer.
 * The deadlines must have been brought up to date (reportCatchUp) first. */
static void reportTimerArm(u32 ms)
{
	u32 next = reportNextMs();

	if(ms > next){
		ms = next;
	}

	swTimerStart(&zclReportingTimer, ms);
}

/*
 * The reporting tick, zclReportingTimer's swTimerTab callback. The timer's
 * period is the time since the last tick; it is taken off every deadline,
 * and the first entry in the table with a deadline at zero is reported. Only
 * one report goes out per tick: when another entry is also due, the next
 * tick is in 100..227 ms. Otherwise the next tick is at the nearest deadline,
 * and with no entry in use the -1 stops the timer.
 */
s32 reportAttrTimerCb(void *arg)
{
	u32 next;
	u8 i;

	reportCountdownsTake(swTimerInterval(arg));

	for(i = 0; i < ZCL_REPORTING_TABLE_NUM; i++){
		reportCfgInfo_t *pEntry = &reportingTab.reportCfgInfo[i];

		if(!pEntry->used){
			continue;
		}

		if((pEntry->reportCntMs == 0) || (reportPending[i] && (reportDueMs[i] == 0))){
			reportAttr(pEntry);
			pEntry->lastSeqNum = zcl_seqNum - 1;
			pEntry->reportCntMs = reportMaxIntervalMs(pEntry);
			reportPending[i] = 0;
			break;
		}
	}

	next = reportNextMs();
	if(next == 0){
		next = (drv_u32Rand() & 127) + 100;
	}

	return next;
}

/*
 * Stop the attribute-reporting tick. app_task calls it, so it is never inlined
 * away despite being one call.
 *
 * The dispatch table refers to a distinct nine-byte timer object. Its storage
 * is defined with the other Tuya timers in app_timer_data.c.
 */
void zcl_reportingTimerStop(void)
{
	swTimerStop(&zclReportingTimer);
}

/*
 * The delay from a change of the entry's attribute to its report: the
 * minimum interval, then
 *
 *   - after a group or broadcast command (lastCmdUnicast clear; also the
 *     case for an entry just added), a random 50..500 ms more. The flag is
 *     then set, so only the first change after such a command is delayed;
 *   - for On/Off, nothing more: with a minimum interval of zero the report
 *     goes out on the next main-loop pass;
 *   - for anything else, at least one 100 ms poll period, plus a random
 *     0..100 ms so that outlets switched together do not report on the same
 *     tick.
 */
static u32 reportChangeDelayMs(reportCfgInfo_t *pEntry)
{
	u32 ms = pEntry->minInterval * 1000;

	if(!pEntry->lastCmdUnicast){
		ms += REPORT_GROUP_DELAY_MIN_MS + (drv_u32Rand() % REPORT_GROUP_DELAY_SPAN_MS);
		pEntry->lastCmdUnicast = 1;
	}else if(!reportIsOnOff(pEntry)){
		if(ms < REPORT_TICK_MS){
			ms = REPORT_TICK_MS;
		}
		ms += drv_u32Rand() % (REPORT_TICK_JITTER_MS + 1);
	}

	return ms;
}

/*
 * The entry's attribute has changed: owe a report. If one is already owed its
 * deadline stands, so a value that keeps changing is not put off; otherwise
 * the report is due after reportChangeDelayMs. Either way the timer is made
 * to fire by the deadline.
 */
void reportAttrEntryStart(reportCfgInfo_t *pEntry)
{
	u8 i = reportEntryIdx(pEntry);

	reportCatchUp();

	if(!reportPending[i]){
		reportDueMs[i] = reportChangeDelayMs(pEntry);
		reportPending[i] = 1;
	}

	reportTimerArm(reportDueMs[i]);
}

/*
 * The entry's configuration has just changed (or it was just added): its
 * maximum-interval deadline starts again from the new maximum interval, and a
 * report already owed is brought forward to the new minimum interval if that
 * is sooner, so the new intervals apply at once.
 */
void reportAttrEntryRestart(reportCfgInfo_t *pEntry)
{
	u8 i = reportEntryIdx(pEntry);
	u32 minMs = pEntry->minInterval * 1000;

	reportCatchUp();

	pEntry->reportCntMs = reportMaxIntervalMs(pEntry);

	if(reportPending[i] && (reportDueMs[i] > minMs)){
		reportDueMs[i] = minMs;
	}

	reportTimerArm(pEntry->reportCntMs);
}

/*
 * Arm every configured entry at once. app_afterJoinCb calls it five seconds
 * after the network comes up. Each entry's maximum-interval deadline starts
 * from its maximum interval, and each owes a first report: after a random
 * 2887..6981 ms for an entry with lastCmdUnicast clear (which is then set),
 * so that a device with a dozen attributes, or many devices joining at once,
 * do not report in the same millisecond; after reportChangeDelayMs for the
 * others.
 */
void reportAttrStartAll(void)
{
	u8 i;

	reportCatchUp();

	for(i = 0; i < ZCL_REPORTING_TABLE_NUM; i++){
		reportCfgInfo_t *pEntry = &reportingTab.reportCfgInfo[i];

		if(!pEntry->used){
			continue;
		}

		pEntry->reportCntMs = reportMaxIntervalMs(pEntry);
		reportPending[i] = 0;

		if(!pEntry->lastCmdUnicast){
			u32 jitter;

			do{
				jitter = drv_u32Rand() & REPORT_START_JITTER_MASK;
			}while(jitter == 0);

			pEntry->lastCmdUnicast = 1;
			reportDueMs[i] = REPORT_START_JITTER_BASE + jitter;
			reportPending[i] = 1;
			reportTimerArm(reportDueMs[i]);
		}else{
			reportAttrEntryStart(pEntry);
		}
	}
}


/*
 * 0x7ec0: walk the table and start a report for any entry whose attribute has
 * moved by more than its configured reportable change.
 *
 * As the ZCL specification has it, an analogue type (zcl_analogDataType)
 * reports when it has moved by more than the reportable change, and a discrete
 * type -- boolean, bitmap, enum, data -- reports on any change at all, since a
 * reportable change has no meaning for it. A discrete value is compared with
 * prevData directly, so only types of a fixed size that fits prevData's eight
 * bytes are checked; strings and wider types report on the interval alone
 * (and when the application calls zcl_reportAttrChanged). When a report is
 * due the current value is copied into prevData, capped at the eight bytes
 * prevData holds, and reportAttrEntryStart schedules the report.
 *
 * One thing to note about the failure path: when zcl_findAttribute cannot find
 * the attribute this **returns** rather than moving to the next entry, so a
 * single entry naming an attribute that no longer exists stops every later
 * entry from being checked on that pass. It is reproduced rather than fixed.
 */
void reportAttrChangeCheck(void)
{
	u8 i;

	for(i = 0; i < ZCL_REPORTING_TABLE_NUM; i++){
		reportCfgInfo_t *pEntry = &reportingTab.reportCfgInfo[i];
		zclAttrInfo_t *pAttrEntry;
		u16 len;
		bool changed;

		if(!pEntry->used){
			continue;
		}

		pAttrEntry = zcl_findAttribute(pEntry->endPoint, pEntry->clusterID,
		                               pEntry->attrID);
		if(!pAttrEntry){
			return;
		}

		len = zcl_getAttrSize(pAttrEntry->type, pAttrEntry->data);

		if(zcl_analogDataType(pAttrEntry->type)){
			changed = reportableChangeValueChk(pAttrEntry->type,
			                                   pAttrEntry->data,
			                                   pEntry->prevData,
			                                   pEntry->reportableChange);
		}else if(zcl_getDataTypeLen(pAttrEntry->type) != 0 &&
		         len <= REPORTABLE_CHANGE_MAX_ANALOG_SIZE){
			changed = (memcmp(pEntry->prevData, pAttrEntry->data, len) != 0);
		}else{
			continue;
		}

		if(changed){
			if(len > REPORTABLE_CHANGE_MAX_ANALOG_SIZE){
				len = REPORTABLE_CHANGE_MAX_ANALOG_SIZE;
			}
			memcpy(pEntry->prevData, pAttrEntry->data, len);
			reportAttrEntryStart(pEntry);
		}
	}
}

/*
 * 0x7818: bring the reporting table up. Read it back from NV, and if that fails
 * start from nothing -- zero the count and clear all sixteen entries.
 *
 * The clear only runs on failure. A successful load has already filled the
 * table, and wiping it afterwards would throw away exactly what was just read.
 * The countdown saved with each entry is stale, so every entry in use starts
 * its maximum-interval deadline afresh.
 */
void zcl_reportingTabInit(void)
{
	u8 i;

	if(zcl_reportingTabLoad()){
		reportingTab.reportNum = 0;

		for(i = 0; i < ZCL_REPORTING_TABLE_NUM; i++){
			zcl_reportCfgInfoEntryClear(&reportingTab.reportCfgInfo[i]);
		}
	}

	for(i = 0; i < ZCL_REPORTING_TABLE_NUM; i++){
		if(reportingTab.reportCfgInfo[i].used){
			reportingTab.reportCfgInfo[i].reportCntMs =
				reportMaxIntervalMs(&reportingTab.reportCfgInfo[i]);
		}
	}
}

/*
 * 0x7844: how many entries are actually going to report.
 *
 * An entry counts only if it is in use *and* its maximum interval is not
 * 0xFFFF. The ZCL specification gives that value the meaning "do not report on
 * a timer", so an entry set to it is configured but dormant, and this is the
 * distinction between the table's occupancy and its activity. reportNum is
 * checked first as a cheap way out when nothing is configured at all.
 */
u8 reportAttrActiveNumGet(void)
{
	u8 num = 0;
	u8 i;

	if(reportingTab.reportNum){
		for(i = 0; i < ZCL_REPORTING_TABLE_NUM; i++){
			if(reportingTab.reportCfgInfo[i].used &&
			   (reportingTab.reportCfgInfo[i].maxInterval != 0xffff)){
				num++;
			}
		}
	}

	return num;
}

/*
 * 0x7fe0: an attribute has changed, so owe a report of it
 * (reportAttrEntryStart).
 *
 * The search matches on all four of endpoint, cluster and attribute, and stops
 * at the **first** entry that matches -- it returns after starting one, rather
 * than continuing through the table. Duplicate configurations for the same
 * attribute would therefore only have their first entry restarted, though
 * zcl_scene_addEntry's equivalent lookup means duplicates should not arise.
 *
 * BYTE-EXACT (round 585). The match is one positive condition guarding the
 * call. Written as four `continue's it was 104 bytes against 108 with 31
 * differing: GCC took r4 as the scratch for the field loads and held the entry
 * pointer in r0 from the start, where the image uses r0 as the scratch, keeps
 * the pointer in r5 and moves it at the call (and needs a `tnop' before the
 * literal pool). The control-flow graph is the same either way -- a rotated
 * loop entered by a jump into the body, four exits to the increment -- and the
 * register choice follows the spelling of the test, not the counter's type
 * (u8, s8, u16 and int all gave 104) or where `pEntry' is declared.
 */
void zcl_reportAttrChanged(u8 endpoint,
                                        u16 clusterId, u16 attrId)
{
	u8 i;

	for(i = 0; i < ZCL_REPORTING_TABLE_NUM; i++){
		reportCfgInfo_t *pEntry = &reportingTab.reportCfgInfo[i];

		if(pEntry->used && pEntry->endPoint == endpoint
		   && pEntry->clusterID == clusterId && pEntry->attrID == attrId){
			reportAttrEntryStart(pEntry);
			return;
		}
	}
}
