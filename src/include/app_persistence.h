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

#ifndef APP_PERSISTENCE_H
#define APP_PERSISTENCE_H
#include "fw.h"

void appAttrsLoadFromNv(void);
void appAttrsSaveToNv(void);
void app_meterCalibLoadFromNv(void);
u8 app_meterCalibSaveToNv(void);

/* app_attrs_load.c, app_attrs_save.c, app_meter_calib_load.c. Each is a
 * single call in its own translation unit so that the caller cannot see the
 * body and inline it, as the firmware does not. */
void app_attrsLoad(void);
void appAttrsSave(void);
void app_meterCalibLoad(void);

/* app_save.c. The firmware calls appAttrsSaveRequest rather than inlining it,
 * which only happens if the compiler cannot see the body. appSysException is
 * the handler user_init.c registers with sys_exceptHandlerRegister: persist
 * whatever changed, then reboot. */
void appAttrsSaveRequest(void);
void appAttrsSavePoll(void);
void appSysException(void);

/* app_schedule_nv.c */
void app_scheduleCfgSaveToNv(void);
void app_calendarCfgSaveToNv(void);

#endif
