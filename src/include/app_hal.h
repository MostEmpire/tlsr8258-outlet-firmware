/*
 * app_hal.h -- app_hal.c, Tuya's thin wrappers over the Telink GPIO and
 * hardware-timer drivers.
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
#ifndef APP_HAL_H
#define APP_HAL_H
#include "fw.h"
#include "drv_callbacks.h"  /* irq_callback, timerCb_t */

/*
 * The whole pin map, as app_ledInit configures it.
 *
 * PB1 drives the LED, PA0 is the button, PB4 and PB5 carry the metering chip's
 * CF and CF1 pulse outputs, PD2 switches the relay and PD3 selects what CF1 is
 * measuring. Everything else the board does not use.
 */
#define LED_PIN        0x102   /* PB1 */
#define BUTTON_PIN     0x001   /* PA0 */
#define METER_CF_PIN   0x110   /* PB4, active power */
#define METER_CF1_PIN  0x120   /* PB5, current or voltage */
#define RELAY_PIN      0x304   /* PD2 */
#define METER_SEL_PIN  0x308   /* PD3, which of the two CF1 reports */

/*
 * Restart the chip at once: FLD_PWDN_CTRL_REBOOT (bit 5) written to
 * reg_pwdn_ctrl, 0x80006f (platform/chip_8258/register.h; libdrv's
 * pm_sleep_drv.h has the same two as reg_pwdn_ctrl_pm and FLD_PWDN_CTRL_REBOOT).
 * Spelt as the address here so the application does not depend on a libdrv
 * header. Nothing after it runs. appSysException and appRebootTimerCb expand it.
 */
static inline __attribute__((always_inline)) void app_reboot(void)
{
	*(volatile u8 *)0x80006f = 0x20;
}

void app_gpioSetupOutput(u32 pin, u8 level);
void app_gpioSetupInput(u32 pin, u8 res);
void app_gpioWrite(u32 pin, u8 level);
void app_gpioIrqSetup(u32 pin, u8 polarity, irq_callback cb);
void app_gpioIrqRisc0Setup(u32 pin, u8 polarity, irq_callback cb);
void app_hwTimerStart(u32 t_us, timerCb_t cb);
void app_hwTimerStop(void);

#endif /* APP_HAL_H */
