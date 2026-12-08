/*
 * app_rf_probe.c -- listening for the production jig.
 *
 * A calibrated plug that boots with no network parks on channel 11 and listens
 * for 300 ms. The jig's packet is recognised by Tuya's framing -- 0x55 0xAA
 * with 0xFB at offset 3 -- and by being loud: anything below -79 dBm is
 * ignored, so only a unit sitting on the test fixture responds.
 *
 * If nothing arrives the plug gives up on the factory and starts commissioning
 * normally.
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
#include "app_user_timers.h"
#include "app_nwk.h"
#include "app_rf.h"
#include "app_runtime.h"
#include "rf_callbacks.h"

#define PROBE_LISTEN_MS   300

#define PROBE_MAGIC_0     0x55
#define PROBE_MAGIC_1     0xaa
#define PROBE_MAGIC_3     0xfb

/* Close range only. */
#define PROBE_MIN_RSSI    (-79)


/* Listen for the production jig for PROBE_LISTEN_MS. */
void app_rfProbeStart(void)
{
	app_rfSetRxHandler(app_rfProbeRxCb);
	app_userTimerAddOneShot(app_rfProbeTimeoutCb, PROBE_LISTEN_MS);
}

/*
 * One received packet. All four tests are one condition rather than four early
 * returns, and that is not cosmetic: written separately the RSSI check compiles
 * to a plain signed branch, while as the last term of an `&&' chain GCC
 * evaluates it into a value with cmp/adc -- which is what the firmware has, and
 * it shares the resulting 1 with the store below.
 */
s32 app_rfProbeRxCb(u8 *pkt, u32 length, u32 timestamp, s8 rssi)
{
	if(pkt[0] == PROBE_MAGIC_0 && pkt[1] == PROBE_MAGIC_1 &&
	   pkt[3] == PROBE_MAGIC_3 && rssi >= PROBE_MIN_RSSI){
		appRfProbeSeen = 1;
		app_rfSetRxHandler(0);
		return 0;
	}
	return -1;
}

/* The listening window has closed. If the jig was heard, hand over to
 * app_rfProbeAccepted; otherwise stop listening and start steering. One shot. */
s32 app_rfProbeTimeoutCb(void)
{
	if(appRfProbeSeen != 0){
		app_rfProbeAccepted(0);
	}else{
		app_rfSetRxHandler(0);
		app_nwkSteerStart(NWK_STEER_SECONDS);
	}
	return -1;
}
