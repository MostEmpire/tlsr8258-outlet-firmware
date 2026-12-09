/*
 * zcl_reporting_tab.c -- the four functions that manage the reporting table.
 *
 * These are the SDK's zigbee/zcl/zcl_reporting.c entry helpers, reconstructed
 * here rather than compiled from the SDK because the rest of that file cannot
 * be: this build's reporting timer does not use the SDK's per-entry countdown,
 * so half the file refers to fields that no longer exist (see
 * zcl_reporting_tab.h). These four are the part that is fully recovered.
 *
 * Only two things differ from the SDK's text, and both follow from the struct:
 *
 *   - Rst and Update no longer set minIntCnt / maxIntCnt. The image is explicit
 *     about this: zcl_reportCfgInfoEntryRst at 0x7930 writes +14/+15 and
 *     +16/+17 and then goes straight to the memset at +24.
 *   - the ZB_EXCEPTION_POST in Update reports line 237, not the line it sits on
 *     here. That number is Tuya's copy of zcl_reporting.c, whose
 *     ZB_EXCEPTION_POST is 12 lines further down than the SDK's line 203 plus
 *     the usual LINE_SHIFT of 22. Passing it explicitly keeps this file
 *     readable; making __LINE__ land on 237 would mean padding the file to a
 *     length that means nothing.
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
#include "sdk_zcl.h"

/* The in-use reporting entry for (endpoint, cluster, attribute), or 0. */
reportCfgInfo_t *zcl_reportCfgInfoEntryFind(u8 endpoint, u16 clusterId, u16 attrID)
{
	for(u8 i = 0; i < ZCL_REPORTING_TABLE_NUM; i++){
		if(reportingTab.reportCfgInfo[i].used){
			if( (reportingTab.reportCfgInfo[i].clusterID == clusterId) &&
				(reportingTab.reportCfgInfo[i].attrID == attrID) &&
				(reportingTab.reportCfgInfo[i].endPoint == endpoint) ){
					return &reportingTab.reportCfgInfo[i];
			}
		}
	}

	return 0;
}

/* The first unused reporting entry, or 0 when the table is full. */
reportCfgInfo_t *zcl_reportCfgInfoEntryFreeGet(void)
{
	for(u8 i = 0; i < ZCL_REPORTING_TABLE_NUM; i++){
		if(reportingTab.reportCfgInfo[i].used == 0){
			return &reportingTab.reportCfgInfo[i];
		}
	}

	return 0;
}

/*
 * Wipe one table entry. The null check is the function's own, not the caller's:
 * zcl_reportingTabInit walks the table and hands each slot straight in, but the
 * lookup helpers above return 0 when nothing matches and their results reach
 * here too.
 *
 * The 40 is sizeof(reportCfgInfo_t) for this build, which is three bytes more
 * than the SDK's -- the size was recovered in an earlier round from the stride
 * zcl_reportCfgInfoEntryFreeGet uses to walk the table, and this memset is an
 * independent confirmation of it.
 */
void zcl_reportCfgInfoEntryClear(reportCfgInfo_t *pEntry)
{
	if(pEntry){
		memset(pEntry, 0, sizeof(reportCfgInfo_t));
	}
}

/* Put an in-use entry back to its default intervals and clear its reportable
 * change; a free entry is left alone. */
void zcl_reportCfgInfoEntryRst(reportCfgInfo_t *pEntry)
{
	if(pEntry->used){
		pEntry->minInterval = pEntry->minIntDft;
		pEntry->maxInterval = pEntry->maxIntDft;
		memset(pEntry->reportableChange, 0, REPORTABLE_CHANGE_MAX_ANALOG_SIZE);
	}
}

/*
 * Apply one Configure Reporting record to an entry. A free entry is filled in
 * as new: its addressing, the intervals (also kept as the defaults), the data
 * type, and the reportable change for analog types; it is then marked used
 * with lastCmdUnicast 0, so its first start is jittered (reportAttrEntryStart),
 * and reportNum is incremented. An entry in use only has its intervals and
 * reportable change updated. An attribute that cannot be found posts an
 * exception but the entry is still added.
 */
void zcl_reportCfgInfoEntryUpdate(reportCfgInfo_t *pEntry, u8 endPoint, u16 profileId, u16 clusterId, zclCfgReportRec_t *pCfgReportRec)
{
	if(!pEntry->used){
		//add new
		pEntry->profileID = profileId;
		pEntry->clusterID = clusterId;
		pEntry->endPoint = endPoint;
		pEntry->attrID = pCfgReportRec->attrID;
		pEntry->minIntDft = pCfgReportRec->minReportInt;
		pEntry->maxIntDft = pCfgReportRec->maxReportInt;
		pEntry->minInterval = pCfgReportRec->minReportInt;
		pEntry->maxInterval = pCfgReportRec->maxReportInt;
		pEntry->dataType = pCfgReportRec->dataType;
		if(zcl_analogDataType(pEntry->dataType)){
			memcpy(pEntry->reportableChange, pCfgReportRec->reportableChange, zcl_getDataTypeLen(pEntry->dataType));
		}

		zclAttrInfo_t *pAttrEntry = zcl_findAttribute(pEntry->endPoint, pEntry->clusterID, pEntry->attrID);
		if(!pAttrEntry){
			//should not happen.
			ZB_EXCEPTION_POST_AT(237, SYS_EXCEPTTION_ZB_ZCL_ENTRY);
		}

		pEntry->used = 1;
		pEntry->lastCmdUnicast = 0;

		reportingTab.reportNum++;
	}else{
		//update
		pEntry->minInterval = pCfgReportRec->minReportInt;
		pEntry->maxInterval = pCfgReportRec->maxReportInt;
		if(zcl_analogDataType(pEntry->dataType)){
			memcpy(pEntry->reportableChange, pCfgReportRec->reportableChange, zcl_getDataTypeLen(pEntry->dataType));
		}
	}
}

/*
 * Whether applying a Configure Reporting record changed an entry, against a
 * copy of it taken before. Only what the record sets counts -- in use, the
 * two intervals and the reportable change -- not the reporting state the tick
 * keeps in the entry, so a record identical to the stored configuration
 * reads as no change. A changed entry has its deadlines restarted
 * (reportAttrEntryRestart), so its new intervals apply at once.
 */
u8 zcl_reportCfgInfoEntryChanged(reportCfgInfo_t *pOld, reportCfgInfo_t *pEntry)
{
	if((pOld->used == pEntry->used) &&
	   (pOld->minInterval == pEntry->minInterval) &&
	   (pOld->maxInterval == pEntry->maxInterval) &&
	   !memcmp(pOld->reportableChange, pEntry->reportableChange, REPORTABLE_CHANGE_MAX_ANALOG_SIZE)){
		return 0;
	}

	if(pEntry->used){
		reportAttrEntryRestart(pEntry);
	}

	return 1;
}

/*
 * Set the +23 field of every entry that is in use, and leave the free ones
 * alone. Sixteen entries, stepped 40 bytes at a time from
 * &reportingTab.reportCfgInfo[0].used -- the firmware walks a pointer, tests
 * the byte it points at, and stores the argument three bytes further on.
 *
 * The parameter is a u8. The function opens by narrowing it with LSL #24 then
 * LSR #24, which is GCC truncating a wider value the caller computed -- writing
 * s8 gives ASR instead and is the one byte in thirty-two that does not match.
 * zcl_cmdHandler is the only caller. The value it passes is (mode != 1), any
 * destination address mode but group -- `subs r0,#1; subs r3,r0,#1;
 * sbcs r0,r3' in the image -- and a frame sent to a reserved broadcast
 * address passes plain zero. So the argument
 * is a boolean -- was this command addressed to this endpoint directly -- and
 * every entry in use is stamped with it.
 */
void zcl_reportingTabUnicastSetAll(u8 value)
{
	u8 i;

	for(i = 0; i < ZCL_REPORTING_TABLE_NUM; i++){
		if(reportingTab.reportCfgInfo[i].used){
			reportingTab.reportCfgInfo[i].lastCmdUnicast = value;
		}
	}
}
