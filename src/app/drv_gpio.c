/*
 * drv_gpio.c -- setting and clearing one GPIO output bit.
 *
 * Telink encodes a pin as (group << 8) | mask, and the output register for a
 * group is REG_ADDR8(0x583 + (group << 3)) -- the groups are eight bytes apart
 * in the register file. Both halves of the encoding are used here: the high
 * byte picks the register, the low byte is the bit.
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
#include "fw.h"
#include "gpio_out.h"

#define GPIO_OUT_BASE   0x800583

#define reg_gpio_out(pin) \
	(*(volatile u8 *)(GPIO_OUT_BASE + (((pin) >> 8) << 3)))

/* Set pin's output bit (pin = group << 8 | mask). */
void gpio_setHigh(u16 pin)
{
	reg_gpio_out(pin) |= (u8)pin;
}

/* Clear pin's output bit. */
void gpio_setLow(u16 pin)
{
	reg_gpio_out(pin) &= ~(u8)pin;
}
