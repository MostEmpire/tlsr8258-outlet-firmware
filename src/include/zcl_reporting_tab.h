/*
 * zcl_reporting_tab.h -- the ZCL reporting table, as this firmware has it.
 *
 * The SDK's reportCfgInfo_t is 37 bytes and there are 4 of them. Here an entry
 * is 40 bytes and there are 16, and the layout is different in the middle. All
 * of it is read out of the image rather than guessed:
 *
 *   zcl_reportCfgInfoEntryFreeGet  0x7900  steps the table with `tadds r2, #40'
 *                                          and stops at `tcmp r3, #16'
 *   zcl_reportCfgInfoEntryUpdate   0x7968  writes every field, so every offset
 *                                          below has an instruction behind it
 *   zcl_reportCfgInfoEntryRst      0x7930  reads +10/+12, writes +14/+16,
 *                                          memsets +24..31 -- and touches
 *                                          nothing else, which is how we know
 *                                          the two interval counters are gone
 *
 * Against the SDK: four bytes appear at the front, minIntCnt and maxIntCnt are
 * gone from the middle, and `used' moves up from the end to +20. The SDK's
 * per-entry countdown is therefore not how this build times reports. What
 * replaced it is the u32 at +0: a countdown in *milliseconds* to the entry's
 * maximum-interval report, decremented by however long has actually elapsed
 * and reloaded with maxInterval * 1000 after each report -- see
 * zcl_reporting.c, which keeps the rest of the reporting state (the deadline
 * of a report owed for a change) in arrays beside the table. Of the three
 * bytes after `used', +21 takes zcl_seqNum - 1 after each report, +22 is not
 * used by this build's reporting code, and +23 is described below.
 *
 * The table is also the NV record (zcl_reporting_nv.c), so this layout is
 * fixed.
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
#ifndef ZCL_REPORTING_TAB_H
#define ZCL_REPORTING_TAB_H

#include "fw.h"

#define ZCL_REPORTING_TABLE_NUM             16    /* SDK: 4  */
#define REPORTABLE_CHANGE_MAX_ANALOG_SIZE    8

typedef struct {
	u32 reportCntMs;        /* +0  ms until the maximum-interval report      */
	u16 profileID;          /* +4  */
	u16 clusterID;          /* +6  */
	u16 attrID;             /* +8  */
	u16 minIntDft;          /* +10 */
	u16 maxIntDft;          /* +12 */
	u16 minInterval;        /* +14 */
	u16 maxInterval;        /* +16 */
	u8  endPoint;           /* +18 */
	u8  dataType;           /* +19 */
	u8  used;               /* +20 SDK has this last                         */
	u8  lastSeqNum;         /* +21 sequence number of the last report sent    */
	u8  reportsLeft;        /* +22 not used                                   */
	u8  lastCmdUnicast;     /* +23 set when the last ZCL command to reach this
	                         * endpoint was addressed *to it* -- any destination
	                         * address mode but group (mode 1), so mode 0 counts
	                         * too -- and the destination was not a reserved
	                         * broadcast (dst_addr > 0xFFFB).
	                         * Cleared for group and broadcast traffic, and for
	                         * an entry that has never been addressed at all.
	                         *
	                         * The value is a boolean. zcl_cmdHandler computes
	                         * it as (mode != 1) -- `subs r0,#1; subs r3,r0,#1;
	                         * sbcs r0,r3' in the image -- and passes 0 outright
	                         * for a broadcast.
	                         *
	                         * The reporting code reads it when a report is
	                         * owed (zcl_reporting.c): while it is clear --
	                         * after group or broadcast traffic, or for an
	                         * entry just added -- the report gets a random
	                         * 50-500 ms on top of the minimum interval, or
	                         * 2887-6981 ms when every entry is started after
	                         * joining, and the flag is then set. */
	u8  reportableChange[REPORTABLE_CHANGE_MAX_ANALOG_SIZE];   /* +24 */
	u8  prevData[REPORTABLE_CHANGE_MAX_ANALOG_SIZE];           /* +32 */
} reportCfgInfo_t;          /* 40 bytes; the SDK's is 37 */

typedef struct {
	u8 reportNum;
	reportCfgInfo_t reportCfgInfo[ZCL_REPORTING_TABLE_NUM];
} zcl_reportingTab_t;       /* 641 bytes; the SDK's is 149 */

/* 0x842750, from the literal pools of every function that walks the table.
 *
 * The alignment is load-bearing, not decoration. -fpack-struct makes the type's
 * own alignment 1, so a plain extern leaves GCC unable to assume anything about
 * the address and it reads attrID with two byte loads. The firmware instead
 * loads the aligned word at +8 and shifts the middle two bytes out of it, which
 * it can only do knowing the table is 4-aligned -- as it would in the
 * translation unit that defines it. Saying so here costs four bytes' difference
 * in zcl_reportCfgInfoEntryFind and nothing else.
 */
extern zcl_reportingTab_t reportingTab __attribute__((aligned(4)));

/* zcl_reporting_storage.c, 0x842294: where a report goes when the attribute
 * is bound nowhere. Nothing else in the image refers to this word and nothing
 * observed writes it, so it holds the .bss zero -- short address 0x0000, the
 * coordinator. */
extern u16 reportDstShortAddr;

/* zigbee/zcl/zcl.h, unchanged in this build -- every field offset below is
 * confirmed by the loads in zcl_reportCfgInfoEntryUpdate. */
typedef struct {
	u8  direction;          /* +0  */
	u16 attrID;             /* +1  */
	u8  dataType;           /* +3  */
	u16 minReportInt;       /* +4  */
	u16 maxReportInt;       /* +6  */
	u16 timeoutPeriod;      /* +8  */
	u8 *reportableChange;   /* +10 */
} zclCfgReportRec_t;

reportCfgInfo_t *zcl_reportCfgInfoEntryFind(u8 endpoint, u16 clusterId,
                                            u16 attrID);
reportCfgInfo_t *zcl_reportCfgInfoEntryFreeGet(void);
void zcl_reportCfgInfoEntryRst(reportCfgInfo_t *pEntry);
void zcl_reportCfgInfoEntryUpdate(reportCfgInfo_t *pEntry, u8 endPoint,
                                  u16 profileId, u16 clusterId,
                                  zclCfgReportRec_t *pCfgReportRec);
void zcl_reportCfgInfoEntryClear(reportCfgInfo_t *pEntry);
u8   zcl_reportCfgInfoEntryChanged(reportCfgInfo_t *pOld,
                                   reportCfgInfo_t *pEntry);

/* zcl_reporting.c: the reporting tick, zclReportingTimer's swTimerTab
 * callback, the stop app_task calls, and the restart of an entry whose
 * configuration changed. */
s32  reportAttrTimerCb(void *arg);
void zcl_reportingTimerStop(void);
void reportAttrEntryRestart(reportCfgInfo_t *pEntry);

#include "zcl_types.h"          /* zclAttrInfo_t */

/* Still assembly, called from here. */
zclAttrInfo_t *zcl_findAttribute(u8 endpoint, u16 clusterId, u16 attrID);
u8   zcl_getDataTypeLen(u8 dataType);          /* 0x4c78 */

#define SYS_EXCEPTTION_ZB_ZCL_ENTRY  0x60

/* The SDK's ZB_EXCEPTION_POST(evt) passes __LINE__, and those numbers reach the
 * image. Tuya's copies of these files are not line-for-line with the SDK's, so
 * the number is passed explicitly and the value is a recovered fact like any
 * other -- see the call sites for where each one was read. */
#include "sdk_ev.h"             /* sys_exceptionPost */
#define ZB_EXCEPTION_POST_AT(line, evt)  sys_exceptionPost((line), (evt))

#endif /* ZCL_REPORTING_TAB_H */
