/*
 * app_hal.c -- Tuya's thin wrappers over the Telink GPIO and hardware-timer
 * drivers.
 *
 * Every one of these is a fixed sequence of driver calls with the awkward
 * arguments already filled in: the pin setup functions always run the same four
 * calls in the same order, the interrupt ones always pair a config with the
 * matching enable, and the timer ones always use timer 0. Nothing here decides
 * anything; the application calls these instead of the driver so the sequences
 * stay in one place.
 *
 * The driver addresses were fixed by ordering rather than by reading the
 * library: drv_gpio.h declares func_set, output_en, input_en,
 * up_down_resistor, write in that order, and output_en (0xf734) and write
 * (0xf784) were already known, which pins the three between them.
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
#include "sdk_drv_gpio.h"
#include "sdk_drv_timer.h"
#include "app_hal.h"
#include "drv_callbacks.h"  /* irq_callback, timerCb_t, ev_poll_callback_t */

/* drv_gpio.h */

#define GPIO_IRQ_MODE        1
#define GPIO_IRQ_RISC0_MODE  2


/* drv_timer.h. Only timer 0 is ever used, and always in mode 0. */

#define APP_HW_TIMER_IDX   0
#define APP_HW_TIMER_MODE  0


/* Make pin a GPIO output and drive it to level. */
void app_gpioSetupOutput(u32 pin, u8 level)
{
	drv_gpio_func_set(pin);
	drv_gpio_output_en(pin, 1);
	drv_gpio_input_en(pin, 0);
	drv_gpio_write(pin, level);
}

/* Make pin a GPIO input with pull-resistor setting res. */
void app_gpioSetupInput(u32 pin, u8 res)
{
	drv_gpio_func_set(pin);
	drv_gpio_output_en(pin, 0);
	drv_gpio_input_en(pin, 1);
	drv_gpio_up_down_resistor(pin, res);
}

void app_gpioWrite(u32 pin, u8 level)
{
	drv_gpio_write(pin, level);
}

/* Attach cb to pin on the GPIO interrupt (GPIO_IRQ_MODE) and enable it;
 * polarity selects the edge. */
void app_gpioIrqSetup(u32 pin, u8 polarity, irq_callback cb)
{
	drv_gpio_irq_config(GPIO_IRQ_MODE, pin, polarity, cb);
	drv_gpio_irq_en(pin);
}

/* The same on the RISC0 interrupt source. */
void app_gpioIrqRisc0Setup(u32 pin, u8 polarity, irq_callback cb)
{
	drv_gpio_irq_config(GPIO_IRQ_RISC0_MODE, pin, polarity, cb);
	drv_gpio_irq_risc0_en(pin);
}

/* Arm hardware timer 0, in system-clock mode, to call cb t_us microseconds
 * from now. */
void app_hwTimerStart(u32 t_us, timerCb_t cb)
{
	drv_hwTmr_init(APP_HW_TIMER_IDX, APP_HW_TIMER_MODE);
	drv_hwTmr_set(APP_HW_TIMER_IDX, t_us, cb, 0);
}

void app_hwTimerStop(void)
{
	drv_hwTmr_cancel(APP_HW_TIMER_IDX);
}
