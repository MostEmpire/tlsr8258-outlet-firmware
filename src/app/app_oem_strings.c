/*
 * app_oem_strings.c -- putting the OEM strings into the Basic cluster.
 *
 * The manufacturer name and model id live back to back in the factory sector,
 * each a ZCL string with its length in the first byte, which is why the model
 * id is found at buf + buf[0] + 1. If the sector has never been programmed a
 * fifteen-byte default is used instead.
 *
 * Rewriting them is the awkward part. The strings share their sector with the
 * IEEE address, and flash cannot be rewritten without erasing the sector, so
 * app_oemInfoStore reads the address out first and puts it back afterwards. An
 * address of all zeroes is treated as never having been set and a fresh one is
 * generated rather than restored -- which is the only reason erasing that
 * sector is survivable at all.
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
#include "app_oem.h"
#include "sdk_drv_flash.h"
#include "sdk_mac_pib.h"
#include "sdk_string.h"
#include "app_button.h"
#include "app_output.h"
#include "app_timers.h"
#include "app_zcl.h"
#include "sdk_drv_nv.h"
#include "zb_storage.h"   /* EXT_ADDR_LEN */

/*
 * The two manufacturer-name and model-id pairs the ten-second gesture chooses
 * between, ready to copy in (appOemStringsTuya and appOemStringsShort,
 * app_oem.h). Their lengths say what
 * they are meant to hold: 24 bytes is a sixteen-character name plus a
 * six-character model, which is Tuya's `_TZxxxx_yyyyyyyy' form, and 13 bytes is
 * a five-character name plus the same model.
 *
 * Two things about them are worth stating rather than glossing. They overlap --
 * appOemStringsShort is sixteen bytes into appOemStringsTuya -- and both
 * currently hold the same fifteen-byte default as appDefaultOemStrings, which
 * fits neither length. So this build ships placeholder contents; the buffers are
 * in .data rather than .rodata and nothing in the image writes them, so they are
 * meant to be patched per product rather than filled in at runtime.
 */

#define OEM_TUYA_LEN        24
#define OEM_SHORT_LEN       13

/* Hold ticks arrive once a second, so this is ten seconds. */
#define OEM_SWITCH_HOLD     10

#define OEM_SWITCH_BLINKS   255
#define OEM_SWITCH_BLINK_MS 150


/*
 * Replace the stored strings. Nothing is erased when the sector is still blank,
 * so the common first-programming case leaves the IEEE address alone.
 */
void app_oemInfoStore(u8 *buf, u8 len)
{
	if(app_oemInfoPresent()){
		u8 ieee[EXT_ADDR_LEN] = {0};

		flash_read(g_u32MacFlashAddr, EXT_ADDR_LEN, ieee);
		app_oemInfoErase();

		if(ieee[0] == 0 && ieee[1] == 0 && ieee[2] == 0 && ieee[3] == 0 &&
		   ieee[4] == 0 && ieee[5] == 0 && ieee[6] == 0 && ieee[7] == 0){
			generateIEEEAddr();
		}else{
			flash_write(g_u32MacFlashAddr, EXT_ADDR_LEN, ieee);
		}
	}

	app_oemInfoWrite(buf, len);
}

/*
 * Install a new pair of strings: commit them to flash and put them straight
 * into the Basic cluster as well.
 *
 * The current pair is read into a buffer that is then never used. That is what
 * the firmware does -- the read cannot be dropped because it writes through a
 * pointer -- and it reads as a leftover from a version that compared the two.
 */
void app_oemInfoReplace(u8 *src, u8 len)
{
	u8 current[OEM_BUF_LEN];
	u8 staged[OEM_BUF_LEN];

	memset(current, 0, OEM_BUF_LEN);
	memset(staged, 0, OEM_BUF_LEN);

	if(!app_oemInfoLoad(current, OEM_BUF_LEN)){
		memcpy(current, appDefaultOemStrings, OEM_DEFAULT_LEN);
	}

	memcpy(staged, src, len);
	app_oemInfoStore(staged, len);

	app_setManufacturerName(src);
	app_setModelId(src + src[0] + 1);
}

/*
 * Put the stored manufacturer name and model id into the Basic cluster, or
 * the built-in default when the factory sector has none. Called once by
 * app_hwInit.
 */
void app_setNamesFromOem(void)
{
	u8 buf[OEM_BUF_LEN];

	memset(buf, 0, OEM_BUF_LEN);

	if(!app_oemInfoLoad(buf, OEM_BUF_LEN)){
		memcpy(buf, appDefaultOemStrings, OEM_DEFAULT_LEN);
	}

	app_setManufacturerName(buf);
	app_setModelId(buf + buf[0] + 1);
}

/* Run the software timers once; app_task calls it on every main-loop pass. */
void app_swTimerPoll(void)
{
	swTimerTask();
}

/*
 * The button descriptor's onHoldTick, reached once a second while the button is
 * held down. Only the tenth second does anything: the LED is put into a blink
 * that does not stop on its own, and the stored identity is swapped for the
 * other of the two. It is a service gesture, not something a user finds.
 */
void app_buttonOnHoldTick(u16 seconds)
{
	if(seconds != OEM_SWITCH_HOLD){
		return;
	}

	app_blinkCh0(OEM_SWITCH_BLINKS, OEM_SWITCH_BLINK_MS, OEM_SWITCH_BLINK_MS);

	/* Tested for *not* being a Tuya name, which is what keeps the short-name
	 * call inline the way the firmware has it. */
	if(!app_oemNameIsTuya()){
		app_oemInfoReplace(appOemStringsTuya, OEM_TUYA_LEN);
	}else{
		app_oemInfoReplace(appOemStringsShort, OEM_SHORT_LEN);
	}
}
