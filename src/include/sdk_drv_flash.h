/*
 * sdk_drv_flash.h -- the SDK's flash wrappers, proj/drivers/drv_flash.h:37-39,
 * defined in proj/drivers/drv_flash.c:49, :61 and :65. They sit above the
 * chip driver in sdk_flash.h and kick the watchdog around writes and erases.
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
#ifndef SDK_DRV_FLASH_H
#define SDK_DRV_FLASH_H
#include "fw.h"

void flash_write(u32 addr, u32 len, u8 *buf);           /* :37 */
void flash_read(u32 addr, u32 len, u8 *buf);            /* :38 */
void flash_erase(u32 addr);                             /* :39 */

#endif
