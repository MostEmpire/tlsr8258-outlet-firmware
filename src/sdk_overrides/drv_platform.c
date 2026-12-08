/*
 * drv_platform.c -- bringing the chip up, and applying the factory trim.
 *
 * 0xf9fc, 408 bytes. Everything that has to happen before any driver runs:
 * wake the CPU, set the clock, put every pin in a known state, work out how big
 * the flash is, start the radio, and -- the part this reconstruction cares
 * about most -- read the crystal trim written at the factory and program it.
 *
 * The trim is one byte. It lives at the start of the calibration sector, and
 * its low six bits are the crystal load-capacitance setting for analog register
 * 0x8A. An unprogrammed byte reads 0xFF, and that value is treated as "no trim
 * was ever written" rather than as a setting -- which is why the check is
 * against 0xFF and not against a range. Only bits 0..5 are taken; the top two
 * bits of 0x8A belong to something else and are preserved.
 *
 * The flash-size logic is the other half. The MAC address and the calibration
 * data live at fixed sector addresses that depend on the part: 0x76000 and
 * 0x77000 on a 512K flash, 0xFF000 and 0xFE000 on a 1M one. Both variables are
 * initialised for the 512K layout, and this corrects them upwards after reading
 * the JEDEC capacity byte from the flash's identification word. It refuses to
 * run at all in the two cases where nothing sensible can be done: a part too
 * small to hold the layout, and a build already configured for 1M running on a
 * 512K part. Both spin forever rather than read a sector that is not there.
 *
 * All of this is skipped on a deep-retention wakeup. SRAM survived, so the
 * random pool is still seeded and the flash size is still known; redoing either
 * would be wasted time on a path that exists to be fast. That same flag is the
 * function's return value, which is how the caller learns whether it is being
 * started or resumed.
 *
 * BYTE-EXACT, 408 bytes. The account of how it got there, and of the two
 * statements that are written the way they are for the image's sake, is above
 * the function.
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
#include "sdk_drv_timer.h"
#include "sdk_flash.h"
#include "sdk_register.h"     /* reg_gpio_pe_ie */

/*
 * GPIO configuration space. One eight-byte block per port at 0x580, stepping by
 * eight: PA, PB, PC, PD, PE. Within a block the bytes are input, input-enable,
 * output-enable, output, polarity, drive-strength, gpio-or-peripheral, and
 * interrupt-enable, which is the layout drv_gpio.c already works from.
 *
 * PA and PD are written a word at a time and the rest a byte at a time. That is
 * not an optimisation -- these are volatile -- it is the ports differing: PA and
 * PD have all eight bytes set, while PB, PC and PE have only some, and PE has
 * only four pins at all, which is what its 0x0F masks mean.
 */
#define reg_gpio_pa_setting1  (*(volatile u32 *)0x800580)
#define reg_gpio_pa_setting2  (*(volatile u32 *)0x800584)
#define reg_gpio_pb_oen       (*(volatile u8  *)0x80058a)
#define reg_gpio_pb_out       (*(volatile u8  *)0x80058b)
#define reg_gpio_pb_gpio      (*(volatile u8  *)0x80058e)
#define reg_gpio_pc_oen       (*(volatile u8  *)0x800592)
#define reg_gpio_pc_out       (*(volatile u8  *)0x800593)
#define reg_gpio_pc_gpio      (*(volatile u8  *)0x800596)
#define reg_gpio_pd_setting1  (*(volatile u32 *)0x800598)
#define reg_gpio_pd_setting2  (*(volatile u32 *)0x80059c)
#define reg_gpio_pe_oen       (*(volatile u8  *)0x8005a2)
#define reg_gpio_pe_out       (*(volatile u8  *)0x8005a3)
#define reg_gpio_pe_ds        (*(volatile u8  *)0x8005a5)
#define reg_gpio_pe_gpio      (*(volatile u8  *)0x8005a6)

/* The two words above, spelled out by the byte each field lands on. */
#define PA_SETTING1   0x00ff8000   /* in 0x00, ie 0x80, oen 0xff, out 0x00 */
#define PA_SETTING2   0x007fff00   /* pol 0x00, ds 0xff, gpio 0x7f, irq 0x00 */
#define PD_SETTING1   0x00ff0000   /* in 0x00, ie 0x00, oen 0xff, out 0x00 */
#define PD_SETTING2   0x00ffff00   /* pol 0x00, ds 0xff, gpio 0xff, irq 0x00 */

/*
 * Pull-up and pull-down selection, in the analog register file rather than the
 * peripheral one, which is why it goes through analog_write. Registers 0x0e to
 * 0x15 cover the ports four pins at a time; 0xbd, 0xbf, 0xc0 and 0xc2 are the
 * matching multi-pin settings. The per-pin decode of the 0x54 written to 0x0f
 * has not been verified, so it is left as the literal the firmware writes.
 */
#define areg_gpio_pull_base   0x0e
#define areg_gpio_pull_count  8

/*
 * Where the crystal trim lives once it is in the chip. The low six bits are the
 * load-capacitance setting; the top two are not ours to touch.
 */
#define areg_xtal_cap         0x8a
#define XTAL_CAP_MASK         0x3f

/* An erased flash byte. The factory trim is absent, not zero, when unwritten. */
#define FLASH_ERASED_BYTE     0xff

/*
 * JEDEC capacity codes, as the third byte of the identification word: the part
 * holds 2^n bytes. The names are the SDK's, from platform/chip_8258/flash.h --
 * `FLASH_ADDR_0F_MAC_ADDR_1M' really is spelled with a zero for an O in
 * proj/drivers/drv_nv.h, and is reproduced here as the vendor wrote it.
 */
#define FLASH_SIZE_256K       0x12
#define FLASH_SIZE_512K       0x13

/*
 * Where the MAC address and the factory calibration sit, per part size. The
 * 512K pair is what the variables are initialised to; the 1M pair is what this
 * function promotes them to when it finds a larger flash.
 *
 * Erasing the MAC sector is not recoverable -- the address is randomised once at
 * the factory and never written again -- so anything that computes this address
 * is worth reading twice.
 */
#define FLASH_ADDR_OF_MAC_ADDR_512K    0x76000
#define FLASH_ADDR_OF_F_CFG_INFO_512K  0x77000
#define FLASH_ADDR_0F_MAC_ADDR_1M      0xff000
#define FLASH_ADDR_OF_F_CFG_INFO_1M    0xfe000

/* clock_init's argument: the system clock in MHz. sysTimerPerUs is set to half
 * of it because the system timer counts at half the CPU clock. */
#define SYS_CLK_MHZ           32
#define SYS_TIMER_PER_US      16

/* rf_drv_init's mode. 8 is 802.15.4 at 250 kbit/s. The parameter is u16 and
 * not u8: the definition in src/libdrv/rf_drv.c zero-extends from sixteen bits
 * on entry, which is what the image does. Nothing changes here -- the argument
 * is a constant either way -- but the declaration should not disagree with the
 * definition. */
#define RF_MODE_ZIGBEE_250K   8

/* drv_hwTmr_init: timer 3, counting the system clock. */
#define TIMER_IDX_3           3
#define TIMER_MODE_SYSCLK     0

/* pm.c and SDK pm.h identify all three wake-state bytes. */
#include "driver_state.h"
#include "analog_drv.h"
#include "clock_drv.h"
#include "pm_drv.h"
#include "radio_drv.h"
#include "random_drv.h"
#include "sdk_drv_hw.h"
#include "sdk_drv_nv.h"


/*
 * BYTE-EXACT, 408 bytes. Round 508 also established that the ORDER OF
 * INITIALISATION HERE IS CORRECT -- which is worth writing down because the
 * disassembly makes it look wrong.
 *
 * Read by address, the image calls rf_drv_init and flash_read_page first
 * and random_generator_init and flash_read_mid last, where this source does
 * the opposite. A compiler may not reorder calls with side effects, so that
 * reads as a real behavioural difference in a hardware init, and it is not
 * one: cfg.py shows the block at 0xfb14 branching BACK to 0xface. The whole
 * `if(!deepRetentionWakeup)' arm is placed out of line after the return,
 * which is basic-block reordering, and execution order is what this source
 * says it is. **Block placement is not execution order**, and the only thing
 * that settles it is the edge list. Reordering the source to match the
 * addresses would have introduced a genuine defect while appearing to fix one.
 *
 * Three things took it from there to byte-exact, each one a statement of what
 * the image does:
 *
 *   1. THE STACK (round 517). The image keeps ONE four-byte slot and puts both
 *      `xtalCap' and `mid' in it. Their live ranges are disjoint -- `mid'
 *      belongs to the cold arm -- so the two can share, but a FUNCTION-SCOPE
 *      declaration counts as live for the whole body and cannot be overlaid.
 *      Scoping `xtalCap' to the braces that use it makes the frame four bytes
 *      (it was eight); moving the declaration without the braces does
 *      nothing, because C scope runs to the end of the enclosing block.
 *
 *   2. ONE HANG. Both refusals -- a part too small, and a 1M build on a 512K
 *      part -- spin in the same `while(1)' in the image (0xfb42): the first
 *      test branches to it and the 1M case falls into it. Written as two
 *      loops, GCC keeps two, which cost two bytes and an alignment pad before
 *      the literal pool (412 bytes, 86 differing). The `goto HANG' says what
 *      the image does. Folding both refusals into one `||' condition instead
 *      is 420 bytes.
 *
 *   3. THE TRIM ADDRESS IS READ FIRST. The image loads g_u32CfgFlashAddr and
 *      then stores the 0xFF default into the trim byte (0xfad4); initialising
 *      the byte first schedules the two the other way round (six bytes).
 *
 * All nine call targets match the image in target and in count, analog_write
 * thirteen times included. callcmp cannot check this function -- units.json
 * has no entry for it -- so cfg.py's call list is the cross-check.
 */
startup_state_e drv_platform_init(void)
{
	u8  deepRetentionWakeup;

	cpu_wakeup_init();
	deepRetentionWakeup = (pmParam.mcu_status == 1);

	clock_init(SYS_CLK_MHZ);
	sysTimerPerUs = SYS_TIMER_PER_US;

	reg_gpio_pa_setting1 = PA_SETTING1;
	reg_gpio_pa_setting2 = PA_SETTING2;
	analog_write(0xbd, 0x00);

	reg_gpio_pb_oen  = 0xff;
	reg_gpio_pb_out  = 0x00;
	analog_write(0xbf, 0xff);
	reg_gpio_pb_gpio = 0xff;

	analog_write(0xc0, 0x00);
	reg_gpio_pc_oen  = 0xff;
	reg_gpio_pc_out  = 0x00;
	analog_write(0xc2, 0xff);
	reg_gpio_pc_gpio = 0xff;

	reg_gpio_pd_setting1 = PD_SETTING1;
	reg_gpio_pd_setting2 = PD_SETTING2;

	reg_gpio_pe_ie   = 0x0f;
	reg_gpio_pe_oen  = 0x0f;
	reg_gpio_pe_out  = 0x00;
	reg_gpio_pe_ds   = 0x0f;
	reg_gpio_pe_gpio = 0x00;

	analog_write(areg_gpio_pull_base + 0, 0x00);
	analog_write(areg_gpio_pull_base + 1, 0x54);
	analog_write(areg_gpio_pull_base + 2, 0x00);
	analog_write(areg_gpio_pull_base + 3, 0x00);
	analog_write(areg_gpio_pull_base + 4, 0x00);
	analog_write(areg_gpio_pull_base + 5, 0x00);
	analog_write(areg_gpio_pull_base + 6, 0x00);
	analog_write(areg_gpio_pull_base + 7, 0x00);

	if(!deepRetentionWakeup){
		u32 mid;
		u8  capacity;

		random_generator_init();

		mid = flash_read_mid();
		capacity = ((u8 *)&mid)[2];

		if(capacity <= FLASH_SIZE_256K){
			goto HANG;
		}

		if(g_u32MacFlashAddr == FLASH_ADDR_0F_MAC_ADDR_1M){
			if(capacity == FLASH_SIZE_512K){
HANG:
				while(1);
			}
		}else if(g_u32MacFlashAddr == FLASH_ADDR_OF_MAC_ADDR_512K){
			if(capacity != FLASH_SIZE_512K){
				g_u32MacFlashAddr = FLASH_ADDR_0F_MAC_ADDR_1M;
				g_u32CfgFlashAddr = FLASH_ADDR_OF_F_CFG_INFO_1M;
			}
		}
	}

	rf_drv_init(RF_MODE_ZIGBEE_250K);

	{
		u32 cfgAddr = g_u32CfgFlashAddr;
		u8  xtalCap = FLASH_ERASED_BYTE;

		flash_read_page(cfgAddr, 1, &xtalCap);

		if(xtalCap != FLASH_ERASED_BYTE){
			xtalCap &= XTAL_CAP_MASK;
			analog_write(areg_xtal_cap,
			             (analog_read(areg_xtal_cap) & ~XTAL_CAP_MASK) | xtalCap);
		}
	}

	drv_hwTmr_init(TIMER_IDX_3, TIMER_MODE_SYSCLK);

	return deepRetentionWakeup;
}
