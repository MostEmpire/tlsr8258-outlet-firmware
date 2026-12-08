/*
 * zcl_onoff.c -- the On/Off cluster server, as this firmware has it.
 *
 * Character for character the SDK's zigbee/zcl/general/zcl_onoff.c, with one
 * case added to the command switch:
 *
 *     case 0xF0:
 *         memcpy(&cmdPayload, pData, 4);
 *         break;
 *
 * That is a manufacturer-specific On/Off command carrying four bytes, and it
 * is how the plug is driven beyond plain on/off/toggle. The SDK's switch ends
 * at ZCL_CMD_ON_WITH_TIMED_OFF (0x42) and answers anything higher with
 * ZCL_STA_UNSUP_CLUSTER_COMMAND; the firmware's dispatch instead reads
 *
 *     cmp #0x42 ; beq  on-with-timed-off
 *     cmp #0x42 ; bcs  -> cmp #0xF0 ; bne unsupported
 *
 * so 0xF0 is the only extra command accepted. The payload is copied raw into
 * the same five-byte union the standard commands use -- `tadds r0, r6, #0 ;
 * tmovs r2, #4 ; tjl memcpy' at 0x9d8e -- and then goes to the ordinary path,
 * which hands it to the application callback and clears SceneValid. Nothing
 * else about the handler differs.
 *
 * What the four bytes mean is the application's business, not this cluster's,
 * and is not established here.
 *
 * zcl_onOff_register and zcl_onOff_startUpOnOff come along because the handler
 * is static: they have to be in the same translation unit to reach it.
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
#include "zcl_include.h"

#define ZCL_CMD_ONOFF_MANUSPECIFIC	0xF0
#define ZCL_CMD_ONOFF_MANUSPECIFIC_LEN	4

static status_t zcl_onOff_cmdHandler(zclIncoming_t *pInMsg);

/*
 * Apply the StartUpOnOff attribute once, when the cluster is registered: set
 * OnOff to off, on, the toggle of its restored value, or leave it at its
 * restored value. Nothing is written when the value would not change, or when
 * either attribute cannot be read.
 */
_CODE_ZCL_ static void zcl_onOff_startUpOnOff(u8 endpoint)
{
	u8 startUpOnOff = 0;
	bool preOnOff = 0;
	u16 attrLen = 0;

	if( (zcl_getAttrVal(endpoint, ZCL_CLUSTER_GEN_ON_OFF, ZCL_ATTRID_START_UP_ONOFF, &attrLen, (u8 *)&startUpOnOff) == ZCL_STA_SUCCESS) &&
		(zcl_getAttrVal(endpoint, ZCL_CLUSTER_GEN_ON_OFF, ZCL_ATTRID_ONOFF, &attrLen, (u8 *)&preOnOff) == ZCL_STA_SUCCESS) ){
			bool dstOnOff = 0;

			if(startUpOnOff == ZCL_START_UP_ONOFF_SET_ONOFF_TO_OFF){
				dstOnOff = ZCL_ONOFF_STATUS_OFF;
			}else if(startUpOnOff == ZCL_START_UP_ONOFF_SET_ONOFF_TO_ON){
				dstOnOff = ZCL_ONOFF_STATUS_ON;
			}else if(startUpOnOff == ZCL_START_UP_ONOFF_SET_ONOFF_TOGGLE){
				dstOnOff = (preOnOff == ZCL_ONOFF_STATUS_ON) ? ZCL_ONOFF_STATUS_OFF : ZCL_ONOFF_STATUS_ON;
			}else if(startUpOnOff == ZCL_START_UP_ONOFF_SET_ONOFF_TO_PREVIOUS){
				dstOnOff = preOnOff;
			}

			if(dstOnOff != preOnOff){
				zcl_setAttrVal(endpoint, ZCL_CLUSTER_GEN_ON_OFF, ZCL_ATTRID_ONOFF, (u8 *)&dstOnOff);
			}
	}
}

/*
 * Register the On/Off cluster server on an endpoint (the SDK's text), then
 * apply StartUpOnOff. Returns the zcl_registerCluster status.
 */
_CODE_ZCL_ status_t zcl_onOff_register(u8 endpoint, u16 manuCode, u8 attrNum, const zclAttrInfo_t attrTbl[], cluster_forAppCb_t cb)
{
	u8 status = ZCL_STA_SUCCESS;

    status = zcl_registerCluster(endpoint, ZCL_CLUSTER_GEN_ON_OFF, manuCode, attrNum, attrTbl, zcl_onOff_cmdHandler, cb);

    if(status == ZCL_STA_SUCCESS){
    	zcl_onOff_startUpOnOff(endpoint);
    }

    return status;
}

/*
 * Handle a client-to-server On/Off command. The payload of the commands that
 * carry one, including the vendor's 0xF0 (four bytes, copied raw), is parsed
 * into cmdPayload and given to the application callback; after the callback
 * the Scenes cluster's SceneValid is cleared. Returns
 * ZCL_STA_UNSUP_CLUSTER_COMMAND for any other command.
 */
_CODE_ZCL_ static status_t zcl_onOff_clientCmdHandler(zclIncoming_t *pInMsg)
{
	u8 status = ZCL_STA_SUCCESS;
	u8 *pData = pInMsg->pData;

	zcl_onoff_cmdPayload_t cmdPayload;
	memset((u8 *)&cmdPayload, 0, sizeof(zcl_onoff_cmdPayload_t));

	switch(pInMsg->hdr.cmd)
	{
		case ZCL_CMD_ONOFF_OFF:
		case ZCL_CMD_ONOFF_ON:
		case ZCL_CMD_ONOFF_TOGGLE:
		case ZCL_CMD_ON_WITH_RECALL_GLOBAL_SCENE:

			break;
		case ZCL_CMD_OFF_WITH_EFFECT:
			cmdPayload.offWithEffect.effectId = pData[0];
			cmdPayload.offWithEffect.effectVariant = pData[1];
			break;
		case ZCL_CMD_ON_WITH_TIMED_OFF:
			cmdPayload.onWithTimeOff.onOffCtrl.onOffCtrl = *pData++;
			cmdPayload.onWithTimeOff.onTime = BUILD_U16(pData[0], pData[1]);
			pData += 2;
			cmdPayload.onWithTimeOff.offWaitTime = BUILD_U16(pData[0], pData[1]);
			pData += 2;
			break;
		case ZCL_CMD_ONOFF_MANUSPECIFIC:
			memcpy((u8 *)&cmdPayload, pData, ZCL_CMD_ONOFF_MANUSPECIFIC_LEN);
			break;
		default:
			status = ZCL_STA_UNSUP_CLUSTER_COMMAND;
			break;
	}

	if(status == ZCL_STA_SUCCESS){
		if(pInMsg->clusterAppCb){
			pInMsg->clusterAppCb(&(pInMsg->addrInfo), pInMsg->hdr.cmd, &cmdPayload);

			u16 attrLen = 0;
			u8 sceneValid = 0;
			if(zcl_getAttrVal(pInMsg->msg->indInfo.dst_ep, ZCL_CLUSTER_GEN_SCENES, ZCL_ATTRID_SCENE_SCENE_VALID, &attrLen, (u8 *)&sceneValid) == ZCL_STA_SUCCESS){
				sceneValid = 0;
				zcl_setAttrVal(pInMsg->msg->indInfo.dst_ep, ZCL_CLUSTER_GEN_SCENES, ZCL_ATTRID_SCENE_SCENE_VALID, (u8 *)&sceneValid);
			}
		}
	}

	return status;
}

/* The cluster's command handler: only the client-to-server direction is
 * supported. */
_CODE_ZCL_ static status_t zcl_onOff_cmdHandler(zclIncoming_t *pInMsg)
{
	if(pInMsg->hdr.frmCtrl.bf.dir == ZCL_FRAME_CLIENT_SERVER_DIR){
		return zcl_onOff_clientCmdHandler(pInMsg);
	}else{
		return ZCL_STA_UNSUP_CLUSTER_COMMAND;
	}
}
