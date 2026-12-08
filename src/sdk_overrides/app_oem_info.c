/*
 * app_oem_info.c -- the OEM strings kept in the factory sector.
 *
 * Tuya stores the manufacturer name and model id in the same flash sector as
 * the IEEE address, sixteen bytes past its start. These four are the whole of
 * the access: erase, a presence test, a write and a read.
 *
 * The presence test reads a single byte into a local pre-set to 0xFF, so an
 * erased sector reads back as "nothing programmed" whether or not the read
 * succeeds.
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
#include "sdk_drv_flash.h"
#include "app_oem.h"
#include "sdk_drv_nv.h"

#define OEM_INFO_OFFSET  16


/* Erase the whole factory sector -- the OEM strings *and* the IEEE address
 * in front of them; the address is lost unless the caller rewrites it. */
void app_oemInfoErase(void)
{
	flash_erase(g_u32MacFlashAddr);
}

/* 1 if the OEM block's first byte has been programmed (is not 0xFF). */
u8 app_oemInfoPresent(void)
{
	u8 first = 0xff;

	flash_read(g_u32MacFlashAddr + OEM_INFO_OFFSET, 1, &first);
	return first != 0xff;
}

/* Program len bytes of OEM strings at sector + 16; the area must be erased. */
void app_oemInfoWrite(u8 *buf, u8 len)
{
	flash_write(g_u32MacFlashAddr + OEM_INFO_OFFSET, len, buf);
}

/* Read len bytes of OEM strings from sector + 16 into buf. */
void app_oemInfoRead(u8 *buf, u8 len)
{
	flash_read(g_u32MacFlashAddr + OEM_INFO_OFFSET, len, buf);
}
