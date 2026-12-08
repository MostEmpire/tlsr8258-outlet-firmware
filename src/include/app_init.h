/*
 * app_init.h -- the application entry points user_init.c calls: hardware
 * bring-up (app_hw_init.c), stack-level initialisation (app_user_init.c) and
 * the main-loop task (app_task.c).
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
#ifndef APP_INIT_H
#define APP_INIT_H
#include "fw.h"

void app_hwInit(void);       /* app_hw_init.c */
void user_app_init(void);    /* app_user_init.c */
void app_task(void);         /* app_task.c */

#endif /* APP_INIT_H */
