/* Two LED channels share a complete callback and blink-state layout. */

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
#ifndef APP_OUTPUT_H
#define APP_OUTPUT_H
#include "fw.h"

/* appBlinkChannels has one entry per channel: the LED pattern and the
 * indicator. */
#define OUTPUT_CHANNELS  2

/* A blink count that is never decremented: keep going until stopped. */
#define BLINK_FOREVER    255

typedef struct {
	void (*initFn)(void);       /* +0 setup hook, previously unknown in tick view */
	void (*onFn)(void);         /* +4 assert output */
	void (*offFn)(void);        /* +8 release output */
	void (*doneFn)(void);       /* +12 pattern completion */
} appBlinkChannelFns_t;

typedef struct {
	appBlinkChannelFns_t fns;
	u16 onMs;                  /* +16 */
	u16 offMs;                 /* +18 */
	u8 phase;                  /* +20: 1 in the on part of a pattern */
	u8 count;                  /* +21: remaining repeats, 255 continuous */
	u8 state;                  /* +22: current output state */
	u8 ticksLeft;              /* +23: remaining 50 ms ticks */
} appBlinkChannel_t;

extern appBlinkChannel_t appBlinkChannels[] __attribute__((aligned(4)));
extern const appBlinkChannelFns_t appLedBlinkChannelFns __attribute__((aligned(4)));
extern const appBlinkChannelFns_t appLedIndicatorChannelFns __attribute__((aligned(4)));
void app_blinkStart(int channel, u8 count, u16 onMs, u16 offMs);
void app_blinkStop(int channel);
void app_blinkChannelInit(int channel, const appBlinkChannelFns_t *fns);
void app_blinkChannelInitCh0(const appBlinkChannelFns_t *fns);
void app_outputSet(int channel, u8 on);

/* app_blink_drv.c: the blink timer's swTimerTab callback. */
s32  app_blinkTick(void *arg);

/* app_blink.c. Channel 0, not the indicator: app_indicatorSet drives
 * channel 1. */
void app_blinkCh0(u8 count, u16 onMs, u16 offMs);
void app_blinkStopCh0(void);

/* app_led.c: the LED functions behind appLedBlinkChannelFns and
 * appLedIndicatorChannelFns (app_led_tables.c). */
void app_ledInit(void);
void app_ledBlinkOn(void);
void app_ledBlinkOff(void);
void app_ledBlinkDone(void);
void app_ledIndicatorOn(void);
void app_ledIndicatorOff(void);

/* app_indicator.c */
void app_indicatorUpdate(void);

/* app_relay.c */
void app_relaySet(u8 on);
void app_indicatorSet(u8 on);

#endif
