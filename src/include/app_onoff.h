/*
 * app_onoff.h -- the On/Off cluster's application side: app_onoff.c,
 * app_onoff_hooks.c and app_onoff_set_cb.c.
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
#ifndef APP_ONOFF_H
#define APP_ONOFF_H
#include "fw.h"

/* app_onoff.c */
void app_onOffSet(u8 cmd);
void app_onOffToggle(void);
void app_onOffApplyStartUp(void);
void app_onOffMfgAttrWritten(u16 attrId, u8 value);
u8   app_onOffCb(void *pAddrInfo, u8 cmdId, void *cmdPayload);

/* app_onoff_hooks.c */
void app_onOffApply(u8 cmd);
void app_onOffTurnOff(void);
void app_onOffTimerRefresh(void);
void app_onOffMfgAttr8000Clear(void);

/* app_onoff_set_cb.c */
void app_onOffSetCb(u8 cmd);

#endif /* APP_ONOFF_H */
