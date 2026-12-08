/* One 37-byte button descriptor; registration copies the six callbacks. */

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
#ifndef APP_BUTTON_H
#define APP_BUTTON_H
#include "fw.h"

/* app_button_input.c and app_button_press.c: the sampling period, the hold
 * repeat period, the last millisecond that still counts as a short press, and
 * the edgeReported value for neither edge. */
#define BUTTON_SAMPLE_MS  10
#define HOLD_TICK_MS      1000
#define LONG_PRESS_MS     4999
#define EDGE_NONE         255

typedef struct {
	void (*onPress)(void);
	void (*onRelease)(void);
	void (*onShortPress)(u16 heldMs);
	void (*onLongPress)(u16 heldMs);
	void (*onHoldThreshold)(void);
	void (*onHoldTick)(u16 seconds);
} appButtonCallbacks_t;

typedef struct {
	u32 pin;                     /* +0 GPIO group/mask */
	u32 pressStartMs;            /* +4 */
	u8 idleLevel;               /* +8 level when released */
	u8 edgeReported;            /* +9: 0 press, 1 release, 255 neither */
	u8 state;                   /* +10: idle/down/threshold/announced */
	u8 holdTicks;               /* +11 elapsed whole seconds, modulo 256 */
	appButtonCallbacks_t cb;    /* +12, six 4-byte function pointers */
	u8 debounce;                /* +36: eight most recent input samples */
} appButton_t;

extern appButton_t appButton[] __attribute__((aligned(4)));
extern appButtonCallbacks_t appButtonCallbacks __attribute__((aligned(4)));
extern u8 appButtonClickCount __attribute__((aligned(4)));
void app_buttonRegister(int idx, u32 pin, int idleLevel,
                        const appButtonCallbacks_t *cb);

/* app_button_press.c */
void app_buttonSample(void);

/* app_button_input.c: swTimerTab callbacks. */
s32  app_buttonSampleCb(void *arg);
s32  app_buttonHoldTickCb(void *arg);

/* app_button.c */
void app_buttonClickCounted(void);
void app_buttonClickTimerStop(void);
s32  app_buttonClickTimeoutCb(void *arg);   /* swTimerTab callback */

/* The appButtonCallbacks the device registers (app_io_data.c). */
void app_buttonOnShortPress(u16 heldMs);     /* app_button_actions.c */
void app_buttonOnLongPress(u16 heldMs);      /* app_button_actions.c */
void app_buttonOnHoldThreshold(void);        /* app_button_actions.c */
void app_buttonOnHoldTick(u16 seconds);      /* app_oem_strings.c */

#endif
