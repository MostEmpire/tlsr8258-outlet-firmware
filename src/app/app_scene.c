/*
 * app_scene.c -- what a scene stores and restores on this device.
 *
 * The Scenes cluster keeps a per-scene extension field holding whatever the
 * application wants replayed when the scene is recalled. An outlet has one
 * thing worth remembering, so the extension field is always the same four
 * bytes: the OnOff cluster ID, a length of one, and the OnOff value.
 *
 * Recall reverses it, and rather than driving the relay directly it hands the
 * stored value to app_onOffCb as though the coordinator had sent that command
 * -- so a recalled scene goes through the same path as a real On or Off, timers
 * and reporting included.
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
#include "app_onoff.h"
#include "app_zcl.h"
#include "app_attributes.h"
#include "app_zcl_tables.h"         /* APP_ENDPOINT */
#include "sdk_zcl_const.h"

/* zigbee/zcl/general/zcl_scene.h */
#define ZCL_CMD_STORE_SCENE        0x04
#define ZCL_CMD_RECALL_SCENE       0x05

/* zigbee/zcl/general/zcl_onoff.h */
#define ZCL_CMD_ONOFF_OFF          0x00
#define ZCL_CMD_ONOFF_ON           0x01

/* The extension field this device writes: cluster, length, value. */
#define SCENE_EXT_CLUSTER_LO       0
#define SCENE_EXT_CLUSTER_HI       1
#define SCENE_EXT_VALUE_LEN        2
#define SCENE_EXT_ON_OFF           3
#define SCENE_EXT_LEN              4

#include "zcl_types.h"             /* zclIncomingAddrInfo_t */
#include "zcl_scene_tab.h"     /* zcl_sceneEntry_t */

extern appOnOffAttrs_t appOnOffAttrs __attribute__((aligned(4)));


/*
 * The Scenes cluster's application callback. Only client-to-server commands on
 * APP_ENDPOINT are acted on. Store Scene writes the OnOff value into the
 * scene's extension field; Recall Scene replays it through app_onOffCb as an
 * Off or On command. Always returns ZCL_STA_SUCCESS.
 */
u8 app_sceneCb(zclIncomingAddrInfo_t *pAddrInfo, u8 cmdId, void *cmdPayload)
{
	zcl_sceneEntry_t *pScene = (zcl_sceneEntry_t *)cmdPayload;

	if(pAddrInfo->dirCluster){
		return ZCL_STA_SUCCESS;
	}

	if(cmdId == ZCL_CMD_STORE_SCENE){
		if(pAddrInfo->dstEp != APP_ENDPOINT){
			return ZCL_STA_SUCCESS;
		}

		pScene->extField[SCENE_EXT_CLUSTER_LO] =
		        (u8)ZCL_CLUSTER_GEN_ON_OFF;
		pScene->extField[SCENE_EXT_CLUSTER_HI] =
		        (u8)(ZCL_CLUSTER_GEN_ON_OFF >> 8);
		pScene->extField[SCENE_EXT_VALUE_LEN] = 1;
		pScene->extField[SCENE_EXT_ON_OFF] = appOnOffAttrs.onOff;
		pScene->extFieldLen = SCENE_EXT_LEN;
	}else if(cmdId == ZCL_CMD_RECALL_SCENE){
		if(pAddrInfo->dstEp != APP_ENDPOINT){
			return ZCL_STA_SUCCESS;
		}

		/* The stored value goes through app_onOffCb as an explicit Off or
		 * On (any non-zero value is on, as ZCL defines the extension field),
		 * so that app_onOffSet sees the change and reports and saves it, and
		 * a value from an Add Scene is never taken for another command. */
		app_onOffCb(pAddrInfo,
		            pScene->extField[SCENE_EXT_ON_OFF] ? ZCL_CMD_ONOFF_ON : ZCL_CMD_ONOFF_OFF,
		            0);
	}

	return ZCL_STA_SUCCESS;
}
