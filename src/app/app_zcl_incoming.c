/*
 * app_zcl_incoming.c -- the application's ZCL foundation-command hook.
 *
 * app_zclRegister hands this to zcl_init, so every foundation command the stack
 * parses arrives here. The SDK's sample applications have the same function and
 * this is recognisably the same code with the cases the outlet does not need
 * removed: of the eight the samples handle, three are left.
 *
 * The three handlers are static and one-line, so they are inlined into the
 * dispatcher exactly as they are in the samples, where they are static too.
 *
 *   ZCL_CMD_READ_RSP     the coordinator answering our read of LocalTime
 *   ZCL_CMD_WRITE        a write to an OnOff attribute
 *   ZCL_CMD_DEFAULT_RSP  a rejected OTA Upgrade End Request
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
#include "sdk_ota.h"
#include "app_onoff.h"
#include "app_schedule.h"
#include "app_zcl.h"
#include "sdk_zcl_const.h"

/* zigbee/zcl/zcl.h */
#define ZCL_CMD_READ_RSP        0x01
#define ZCL_CMD_WRITE           0x02
#define ZCL_CMD_DEFAULT_RSP     0x0b

/* zigbee/ota/ota.h */
#define ZCL_CMD_OTA_UPGRADE_END_REQ            0x06
#define IMAGE_UPGRADE_STATUS_DOWNLOAD_COMPLETE 0x02

/*
 * Only the head of aps_data_ind_t is modelled. The full structure carries the
 * addresses, LQI and security status as well, none of which this file reads,
 * and cluster_id is the last field it needs -- everything below +10 is left out
 * deliberately rather than guessed at.
 */
typedef struct {
	u8  dst_addr_mode;   /* +0 */
	u8  dst_ep;          /* +1 */
	u16 dst_addr;        /* +2 */
	u8  src_addr_mode;   /* +4 */
	u8  src_ep;          /* +5 */
	u16 profile_id;      /* +6 */
	u16 cluster_id;      /* +8 */
} aps_data_ind_head_t;

/* zb_api.h:36. Tagged as the SDK tags it, which is the tag zclIncoming_t's
 * msg pointer names; this completes it with the view this file reads. */
typedef struct apsdeDataInd_s {
	aps_data_ind_head_t indInfo;
} apsdeDataInd_t;

/* zclHdr_t and zclIncoming_t; the header is what puts the command ID at +32
 * of the message. */
#include "zcl_types.h"

typedef struct {
	u16 attrID;          /* +0 */
	u8  status;          /* +2 */
	u8  dataType;        /* +3 */
	u8 *data;            /* +4 */
} zclReadRspStatus_t;    /* 8 */

typedef struct {
	u8 numAttr;                      /* +0 */
	zclReadRspStatus_t attrList[1];  /* +1 */
} zclReadRspCmd_t;

typedef struct {
	u16 attrID;          /* +0 */
	u8  dataType;        /* +2 */
	u8 *attrData;        /* +3 */
} zclWriteRec_t;         /* 7 */

typedef struct {
	u8 numAttr;                 /* +0 */
	zclWriteRec_t attrList[1];  /* +1 */
} zclWriteCmd_t;

typedef struct {
	u8 commandID;        /* +0 */
	u8 statusCode;       /* +1 */
} zclDefaultRspCmd_t;


/*
 * Read responses are only of interest for the Time cluster: the outlet reads
 * LocalTime from the coordinator and nothing else. A failed read is dropped
 * before its value is looked at.
 */
static void app_zclReadRspCmd(u16 clusterId, zclReadRspCmd_t *pReadRspCmd)
{
	if(clusterId != ZCL_CLUSTER_GEN_TIME){
		return;
	}
	if(pReadRspCmd->attrList[0].status != ZCL_STA_SUCCESS){
		return;
	}

	app_timeReadRspCb(pReadRspCmd->attrList[0].attrID,
	                  pReadRspCmd->attrList[0].dataType,
	                  pReadRspCmd->attrList[0].data);
}

/*
 * Writes are only of interest for OnOff, where Tuya's manufacturer-specific
 * attributes live. Only the first byte of the value is passed on, which is all
 * any of them are.
 */
static void app_zclWriteReqCmd(u16 clusterId, zclWriteCmd_t *pWriteReqCmd)
{
	if(clusterId != ZCL_CLUSTER_GEN_ON_OFF){
		return;
	}

	app_onOffMfgAttrWritten(pWriteReqCmd->attrList[0].attrID,
	                        pWriteReqCmd->attrList[0].attrData[0]);
}

/*
 * Straight out of the SDK sample: a coordinator that rejects our Upgrade End
 * Request while the image is already downloaded leaves the client stuck waiting
 * to be told to switch over, so the transfer is abandoned.
 */
static void app_zclDfltRspCmd(zclDefaultRspCmd_t *pDftRspCmd)
{
	if((pDftRspCmd->commandID == ZCL_CMD_OTA_UPGRADE_END_REQ) &&
	   (pDftRspCmd->statusCode == ZCL_STA_ABORT)){
		if(zcl_attr_imageUpgradeStatus ==
		   IMAGE_UPGRADE_STATUS_DOWNLOAD_COMPLETE){
			ota_upgradeAbort();
		}
	}
}

/*
 * The ZCL foundation-command hook (zcl_init): read responses go to the time
 * sync, OnOff writes to the manufacturer attributes, and default responses to
 * the OTA abort check. Other commands are ignored.
 */
void app_zclProcessIncoming(zclIncoming_t *pInHdlrMsg)
{
	switch(pInHdlrMsg->hdr.cmd){
		case ZCL_CMD_READ_RSP:
			app_zclReadRspCmd(pInHdlrMsg->msg->indInfo.cluster_id,
			                  pInHdlrMsg->attrCmd);
			break;
		case ZCL_CMD_WRITE:
			app_zclWriteReqCmd(pInHdlrMsg->msg->indInfo.cluster_id,
			                   pInHdlrMsg->attrCmd);
			break;
		case ZCL_CMD_DEFAULT_RSP:
			app_zclDfltRspCmd(pInHdlrMsg->attrCmd);
			break;
		default:
			break;
	}
}
