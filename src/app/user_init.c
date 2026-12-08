/*
 * user_init.c -- the entry point the SDK calls once the stack is ready.
 *
 * apps/common/main.c calls user_init(isRetention) after cstartup and the
 * platform bring-up. Everything the application owns starts here: the hardware,
 * the Zigbee stack, the application's own init, the exception handler, the idle
 * task, and finally BDB, which is what actually begins commissioning.
 *
 * The argument is not used. It is kept because the SDK's prototype has it and
 * the call is made through that prototype.
 *
 * The middle of the function is the SDK's bdb_preInstallCodeLoad written out
 * inline rather than called -- it is not a separate function in this image. It
 * matches the SDK source line for line, including the 16 bytes of 0xff it
 * compares against, which is why the two flag bits after it stand out: those
 * are the application's own, and nothing found so far says what they mean.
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
#include "sdk_bdb.h"
#include "sdk_drv_flash.h"
#include "sdk_ev_poll.h"
#include "sdk_string.h"
#include "sdk_ev.h"
#include "app_init.h"
#include "app_persistence.h"
#include "drv_callbacks.h"  /* irq_callback, timerCb_t, ev_poll_callback_t */

#include "app_state.h"
#include "bdb_commission.h"
#include "zb_initialize.h"
#include "app_bdb.h"            /* appBdbCommissionSetting, appBdbAppCb */
#include "app_zcl_tables.h"     /* appSimpleDesc */

/*
 * proj/drivers/drv_nv.h. The 1M-flash variant of the SDK puts the pre-install
 * code at 0xFD000; this part uses the 512K layout, and the firmware's literal
 * is 240 << 11, which is this.
 */
#define CFG_PRE_INSTALL_CODE   0x78000

/*
 * The application's ev_poll_e. EV_POLL_ED_DETECT is 0, established in
 * lib/mac_phy.c's rf_init, and registering the main task on the idle slot is the SDK
 * sample-app idiom. The value here is 2 rather than the samples' 3, so this
 * build's enum has one fewer entry ahead of it -- an outlet is mains-powered
 * and speaks no HCI, so it needs neither of the two the samples list.
 */
#define EV_POLL_IDLE   2


/* app_state_data.c owns the erased-flash sentinel copied to the stack below. */

void user_init(bool isRetention)
{
	app_hwInit();
	zb_init();
	user_app_init();

	sys_exceptHandlerRegister(appSysException);
	ev_on_poll(EV_POLL_IDLE, app_task);

	/*
	 * Scoped, because that is where the firmware materialises the 16 bytes
	 * of 0xff -- after ev_on_poll rather than in the prologue. The
	 * declaration order is the SDK's and it is load-bearing: GCC lays these
	 * out from the top of the frame down, so invalidInstallCode has to come
	 * first to land at sp+32 with derivedKey at sp+0.
	 */
	{
		u8 invalidCode[SEC_KEY_LEN];
		u8 installCode[SEC_KEY_LEN];
		u8 derivedKey[SEC_KEY_LEN];

		memcpy(invalidCode, invalidInstallCode, SEC_KEY_LEN);
		flash_read(CFG_PRE_INSTALL_CODE, SEC_KEY_LEN, installCode);

		if(memcmp(installCode, invalidCode, SEC_KEY_LEN)){
			tl_bdbUseInstallCode(installCode, derivedKey);

			appState.linkKeyType = SS_UNIQUE_LINK_KEY;
			memcpy(appState.linkKey, derivedKey, SEC_KEY_LEN);

			appState.commissionFlags.installCodeFlag0 = 1;
			appState.commissionFlags.installCodeFlag1 = 1;
		}
	}

	bdb_init((u8 *)&appSimpleDesc, &appBdbCommissionSetting, &appBdbAppCb, 1);
}
