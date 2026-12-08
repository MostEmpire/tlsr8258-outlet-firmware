/*
 * zcl_rx.c -- the hand-off from the APS layer to ZCL.
 *
 * 0x51fc, sixteen bytes. Everything an incoming ZCL frame does begins here, and
 * all this does is get off the callback: it posts zcl_cmdHandler to the task
 * queue with the APS indication as its argument, so the frame is parsed from
 * the main loop rather than from whatever context delivered it.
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
#include "zb_task_queue.h"   /* tl_zbTaskPost */
#include "sdk_zcl.h"
#include "zcl_lib.h"


/* APS data indication for ZCL: post zcl_cmdHandler with it to the task queue. */
void zcl_rx_handler(void *pData)
{
	tl_zbTaskPost(zcl_cmdHandler, pData);
}
