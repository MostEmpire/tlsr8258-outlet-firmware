/*
 * sdk_drv_gpio.h -- the SDK's GPIO driver wrappers, proj/drivers/drv_gpio.h,
 * defined in proj/drivers/drv_gpio.c (compiled by the source-only build).
 *
 * drv_gpio_irq_config's mode and polarity are the enums drv_gpioIrqMode_t and
 * drv_gpioPoll_e; -fshort-enums makes both one byte, spelled u8 here so that
 * this header does not have to bring the enumerators (app_hal.c names the
 * values it uses as macros).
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
#ifndef SDK_DRV_GPIO_H
#define SDK_DRV_GPIO_H
#include "fw.h"
#include "drv_callbacks.h"      /* irq_callback */

int  drv_gpio_irq_config(u8 mode, u32 pin, u8 polarity,
                         irq_callback gpio_irq_callback);       /* :51 */
void drv_gpio_irq_en(u32 pin);                                  /* :61 */
void drv_gpio_irq_risc0_en(u32 pin);                            /* :62 */
void drv_gpio_func_set(u32 pin);                                /* :69 */
void drv_gpio_output_en(u32 pin, bool enable);                  /* :70 */
void drv_gpio_input_en(u32 pin, bool enable);                   /* :71 */
void drv_gpio_up_down_resistor(u32 pin, u8 res);                /* :72 */
void drv_gpio_write(u32 pin, bool value);                       /* :73 */

/* drv_gpio.c:60, the head of LIST(gpioIrqHandlerQ): file-static in the SDK;
 * sdkbuild.py exports that same word under this name so that drv_gpio_irq.c
 * dispatches over the list drv_gpio_irq_config registers into. 0x8423ac. */
extern void *gpioIrqHandlerQ_list;

#endif
