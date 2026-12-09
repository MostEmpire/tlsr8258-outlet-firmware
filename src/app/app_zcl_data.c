/* Application-owned ZCL storage, zeroed by the startup BSS clear.
 * The Scene members share one object; table pointers are not independent data.
 * Scalar consumer declarations retain their original alignment knowledge. */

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
#include "app_attributes.h"

u16 zclIdentify_identify_time;
u8 zclGroup_group_name_support;
appSceneAttrs_t appSceneAttrs __attribute__((aligned(4)));
appTimeTuyaStorage_t appTimeTuyaStorage
    __attribute__((aligned(4), section(".bss.appTimeTuyaStorage")));

/* Export the endpoint member under its original scalar ABI. An interior data
 * alias cannot be expressed with GCC's C alias attribute. This assembler
 * declaration emits no instructions or storage: it names byte 148 of the C
 * object above. The section is explicit so this is a relocatable definition,
 * not an alias to a COMMON or absolute symbol. Keep the offset checked here. */
typedef char endpoint_offset_check[
    __builtin_offsetof(appTimeTuyaStorage_t, srcEndpoint) == 148 ? 1 : -1];
__asm__(".global appSrcEndpoint\n"
        ".set appSrcEndpoint, appTimeTuyaStorage+148\n"
        ".type appSrcEndpoint, %object\n"
        ".size appSrcEndpoint, 1\n");

appMeteringAttrs_t appMeteringAttrs
    __attribute__((aligned(4), section(".bss.appMeteringAttrs")));
typedef char on_time_offset_check[
    __builtin_offsetof(appMeteringAttrs_t, onTimeTicks) == 8 ? 1 : -1];
/* Same scalar-ABI export, naming the u16 already owned by the C structure. */
__asm__(".global appOnOffOnTimeTicks\n"
        ".set appOnOffOnTimeTicks, appMeteringAttrs+8\n"
        ".type appOnOffOnTimeTicks, %object\n"
        ".size appOnOffOnTimeTicks, 2\n");

/* Metering Multiplier and Divisor: CurrentSummationDelivered counts 10 Wh
 * (app_meter.c), so the summation times 1/100 is kWh, the unit 0x0300 names.
 * Words rather than three-byte arrays; the UINT24 attributes read the low
 * three bytes. Both are read-only constants, so they live in flash (.rodata,
 * read in place): an initialised RAM object would grow .data, which has no
 * room left before .bss in linker/firmware.ld. */
const u32 appMeteringMultiplier = 1;
const u32 appMeteringDivisor = 100;
