/*
 * zcl_interpan.c -- sending a ZCL command outside the network.
 *
 * 0x50a8, 340 bytes. Inter-PAN frames are how a device talks to one it has not
 * joined: touchlink commissioning happens before there is a network to send
 * over, so the frame goes out addressed but unassociated. This builds the ZCL
 * header by hand, appends the payload and hands the whole thing to af_dataSend.
 *
 * Eleven arguments, four in registers and seven on the stack, which is why the
 * prologue spends twenty bytes shuffling them. Every one of them is either a
 * field of the header or an argument passed straight through.
 *
 * The header is assembled a bit at a time into the first byte, and the firmware
 * reads that byte back before each write. That is not clumsiness -- it is what a
 * bitfield struct compiles to, one read-modify-write per field, and the closing
 * `reserved = 0' is the fifth. Written as a single composed byte it would be
 * one store, and this is five.
 *
 * The manufacturer code is what makes the header variable-length: when it is
 * non-zero it takes two bytes after the frame control and pushes the sequence
 * number and command along. The header length is then truncated to eight bits
 * before it is used, which is visible in the image and is the reason the length
 * is kept in a u8 here rather than in a pointer difference.
 *
 * Parked at 336 bytes against 340, with 34 of them differing -- down from 242 on
 * the first draft. Three source changes account for all of that, and the first
 * two are the same lesson twice:
 *
 *   `apsCnt' is initialised immediately before the call that fills it, not at
 *   its declaration. Written as `u8 apsCnt = 0;' at the top of the function its
 *   address becomes live there and stays live to the end, which costs a
 *   register, pushes an argument onto the stack and grows the frame from 28 to
 *   32 -- shifting every incoming stack argument and making almost the whole
 *   function differ. Moving one assignment took 242 differing bytes to 76.
 *
 *   The header pointer is kept, not the header length. The firmware caches
 *   `pBuf + hdrLen' and derives the length from it; keeping a separate u8
 *   length costs a second live value. 76 to 70.
 *
 *   The frame length is computed before the inter-PAN cluster test, not in the
 *   call's argument list after it. 70 to 34.
 *
 * BYTE-EXACT AND PLACED since round 465, and the last two differences were
 * both **order in the source**, not construct:
 *
 *   The return is `status == 0 ? SUCCESS : INSUFFICIENT_SPACE', not
 *   `status ? INSUFFICIENT_SPACE : SUCCESS'. The two say the same thing and
 *   this compiler lowers them differently: the second gets a compare and a
 *   jump, the first the branchless `0x89 & -(status != 0)' the image has.
 *   Four bytes and thirty differing, from moving a `== 0' to the front.
 *   Earlier rounds recorded this as an if-conversion no source spelling could
 *   reach and listed five that failed; none of the five was this one.
 *
 *   The two inter-PAN cluster ids are tested in the **opposite order** to the
 *   one the code runs them in. Source order 0x1000 then 0x1888 compiles to
 *   0x1888 then 0x1000, which is the `||'-comes-out-reversed rule round 455
 *   recorded -- and here it is visible only in the literal pool, because the
 *   comparisons themselves were already in the right order. Four bytes, and
 *   they are two pool words swapped.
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
#include "fw.h"
#include "sdk_ev_buffer.h"
#include "sdk_string.h"
#include "af_data.h"
#include "sdk_zcl_const.h"
#include "sdk_aps.h"

/* Telink's ZCL frame control, low to high. The reserved bits are cleared
 * explicitly rather than left alone, so a recycled buffer cannot leak them. */
typedef struct {
	u8 type       : 2;   /* 0 profile-wide, 1 cluster-specific */
	u8 manufSpec  : 1;
	u8 dir        : 1;   /* 0 client to server, 1 server to client */
	u8 disDefResp : 1;
	u8 reserved   : 3;
} zclFrameCtrl_t;

#define ZCL_FRAME_TYPE_PROFILE_CMD    0
#define ZCL_FRAME_TYPE_SPECIFIC_CMD   1

/*
 * The two clusters this build sends inter-PAN. 0x1000 is touchlink
 * commissioning, which is the reason the mechanism exists at all. 0x1888 is not
 * a cluster identifier this reconstruction has been able to place -- it is
 * outside the standard ranges and does not appear anywhere else in the image --
 * so it is recorded as the literal the firmware tests and named for what the
 * test does with it rather than for what it is.
 */
#define ZCL_CLUSTER_TOUCHLINK_COMMISSIONING   0x1000
#define ZCL_CLUSTER_INTERPAN_UNIDENTIFIED     0x1888

/*
 * Slack over the payload when the buffer is taken: enough for the largest
 * header this builds -- frame control, two bytes of manufacturer code, sequence
 * number and command is five -- with three to spare.
 */
#define ZCL_INTERPAN_HDR_MAX          8

/* zb_af.h:218, the destination endpoint descriptor. Only the transmit options
 * are written here, but the whole record is the one af_dataSend reads. */
#include "af_types.h"           /* epInfo_t */


status_t zcl_sendInterPANCmd(u8 srcEp, epInfo_t *pDstEpInfo, u16 clusterId, u8 cmd,
                       u8 specific, u8 direction, u8 disableDefaultRsp,
                       u16 manuCode, u8 seqNo, u16 cmdPldLen, u8 *cmdPld)
{
	u8 *pBuf;
	u8 *pCmd;
	u16 frameLen;
	u8  apsCnt;
	u8  status;
	zclFrameCtrl_t *pFrmCtrl;

	pBuf = (u8 *)ev_buf_allocate(cmdPldLen + ZCL_INTERPAN_HDR_MAX);
	if(!pBuf){
		return ZCL_STA_INSUFFICIENT_SPACE;
	}
	pFrmCtrl = (zclFrameCtrl_t *)pBuf;
	pFrmCtrl->type       = specific ? ZCL_FRAME_TYPE_SPECIFIC_CMD
	                                : ZCL_FRAME_TYPE_PROFILE_CMD;
	pFrmCtrl->manufSpec  = manuCode ? 1 : 0;
	pFrmCtrl->dir        = direction;
	pFrmCtrl->disDefResp = disableDefaultRsp;
	pFrmCtrl->reserved   = 0;

	pCmd = pBuf + 1;
	if(manuCode){
		*pCmd++ = (u8)manuCode;
		*pCmd++ = (u8)(manuCode >> 8);
	}
	*pCmd++ = seqNo;
	*pCmd++ = cmd;

	pCmd = pBuf + (u8)(pCmd - pBuf);
	memcpy(pCmd, cmdPld, cmdPldLen);
	frameLen = (u16)(cmdPldLen + (pCmd - pBuf));

	if(clusterId == ZCL_CLUSTER_TOUCHLINK_COMMISSIONING ||
	   clusterId == ZCL_CLUSTER_INTERPAN_UNIDENTIFIED){
		/* Bit 7, APS_TX_OPT_INTRA_PAN in the SDK, despite the name:
		 * it routes the frame out inter-PAN instead of through the
		 * network. */
		pDstEpInfo->txOptions |= APS_TX_OPT_INTRA_PAN;
	}

	apsCnt = 0;
	status = af_dataSend(srcEp, pDstEpInfo, clusterId,
	                     frameLen, pBuf, &apsCnt);
	ev_buf_free(pBuf);

	return status == 0 ? ZCL_STA_SUCCESS : ZCL_STA_INSUFFICIENT_SPACE;
}
