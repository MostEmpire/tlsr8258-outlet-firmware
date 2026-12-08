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

#ifndef APP_NWK_HOOKS_H
#define APP_NWK_HOOKS_H
#include "fw.h"

/* Eight TC32 pointers, 32 bytes at 0x8424d8. Round 213 traced every
 * reference: +24 is initialized to NULL and never read in this firmware. */
typedef struct {
	void (*onStartUnjoined)(void);
	void (*onStartJoined)(void);
	void (*onSteerStart)(void);
	void (*onCommissioned)(void);
	void (*onFormationDone)(void);
	void (*onSteerTimeout)(void);
	void (*unusedCallback)(void);
	void (*onJoinFailed)(void);
} appNwkHooks_t;

/* app_network_data.c. Plain here: app_bdb.c, app_nwk.c and app_nwk_retry.c
 * each redeclare it 4-aligned, app_af.c's copy-in sees it unaligned. */
extern appNwkHooks_t appNwkHooks;

/* app_af.c: install the table above. */
void app_nwkHooksSet(const void *hooks);

/* app_nwk_hooks.c */
void app_nwkHooksInstall(void);
s32  app_afterJoinCb(void *arg);
s32  appRebootTimerCb(void *arg);
void app_zdoLeaveCnfCb(void *p);

#endif
