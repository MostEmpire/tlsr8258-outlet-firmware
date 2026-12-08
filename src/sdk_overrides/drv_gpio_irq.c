/*
 * drv_gpio_irq.c -- GPIO interrupt dispatch.
 *
 * The SDK's proj/drivers/drv_gpio.c, with one behavioural change this build
 * made: when a queue entry matches the mode but has no callback, the SDK falls
 * through and keeps walking the list, while this firmware stops. So the break
 * is outside the null check here, not inside it:
 *
 *     if(pList->mode == mode){          if(pList->mode == mode){
 *         if(pList->gpio_irq_callback){     if(pList->gpio_irq_callback){
 *             ...callback();                    ...callback();
 *             break;                        }
 *         }                                 break;          <-- moved out
 *     }                                 }
 *
 * The three handlers are here too, not because they differ -- they do not --
 * but because drv_gpio_irq_process is static, so they have to be in the same
 * translation unit to reach it.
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
#include "sdk_list.h"
#include "sdk_drv_gpio.h"       /* gpioIrqHandlerQ_list */
#include "drv_callbacks.h"  /* irq_callback, timerCb_t, ev_poll_callback_t */

typedef enum {
	GPIO_IRQ_INVALID,
	GPIO_IRQ_MODE,
	GPIO_IRQ_RISC0_MODE,
	GPIO_IRQ_RISC1_MODE,
} drv_gpioIrqMode_t;

typedef struct gpio_conf_list {
	struct gpio_conf_list *next;
	irq_callback           gpio_irq_callback;
	u32                    pin;
	u8                     mode;        /* drv_gpioIrqMode_t, -fshort-enums */
	u8                     polarity;    /* drv_gpioPoll_e */
} gpio_conf_list;

/* proj/common/list.h: LIST(name) declares a static void* head and a list_t
 * pointing at it. Declared exactly that way here on purpose -- the firmware
 * passes the head's address as a constant, which only happens if the compiler
 * can see the list_t is a fixed pointer to it. An `extern list_t' would make it
 * load the variable instead, and the very first instruction would differ.
 * list_t itself is sdk_list.h's; the head, gpioIrqHandlerQ_list, is
 * sdk_drv_gpio.h's. */
static list_t gpioIrqHandlerQ = (list_t)&gpioIrqHandlerQ_list;

/*
 * Run the callback of the first registered GPIO interrupt entry whose mode
 * matches. Only that entry is considered: the walk stops there even when it
 * has no callback (the change from the SDK, see the file header).
 */
static void drv_gpio_irq_process(drv_gpioIrqMode_t mode)
{
	if(listLength(gpioIrqHandlerQ)){
		gpio_conf_list *pList = listHead(gpioIrqHandlerQ);
		while(pList){
			if(pList->mode == mode){
				if(pList->gpio_irq_callback){
					pList->gpio_irq_callback();
				}
				break;
			}

			pList = pList->next;
		}
	}
}

/* The three interrupt entry points, one per GPIO interrupt source (GPIO,
 * RISC0, RISC1); each dispatches to the entry registered for its mode. */
void drv_gpio_irq_handler(void)
{
	drv_gpio_irq_process(GPIO_IRQ_MODE);
}

void drv_gpio_irq_risc0_handler(void)
{
	drv_gpio_irq_process(GPIO_IRQ_RISC0_MODE);
}

void drv_gpio_irq_risc1_handler(void)
{
	drv_gpio_irq_process(GPIO_IRQ_RISC1_MODE);
}
