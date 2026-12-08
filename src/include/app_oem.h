/* The two service-gesture read ranges overlap inside one 32-byte region. */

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
#ifndef APP_OEM_H
#define APP_OEM_H
#include "fw.h"

/* app_oem_name.c and app_oem_strings.c: the record buffer, and the length of
 * the default manufacturer name. */
#define OEM_BUF_LEN      128
#define OEM_DEFAULT_LEN  15

extern u8 appDefaultOemStrings[15];
extern u8 appOemStringsTuya[32];
#define appOemStringsShort (appOemStringsTuya + 16)

/* lib/app_oem_info.c: the OEM information record in flash. */
u8   app_oemInfoPresent(void);
void app_oemInfoRead(u8 *buf, u8 len);
void app_oemInfoWrite(u8 *buf, u8 len);
void app_oemInfoErase(void);

/* app_oem_load.c */
u8   app_oemInfoLoad(u8 *buf, u8 len);

/* app_oem_name.c */
u8   app_oemNameIsTuya(void);

/* app_oem_strings.c */
void app_setNamesFromOem(void);

#endif
