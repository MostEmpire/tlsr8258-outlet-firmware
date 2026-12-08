/*
 * ev_init.c -- two initialisers for the event layer.
 *
 * Both found by tools/callscan.py as call targets with no name. Neither is in
 * the SDK's sources; they are in the closed library alongside the rest of the
 * event machinery.
 *
 *   0xf0c0  clears the timer table outright: memset(ev_timer, 0, 684). The
 *           length arrives as `movs r2, #171; lsl r2, #2', so it is 171 words,
 *           which is the size of the object at ev_timer.
 *   0xee18  a one-line wrapper: push lr, call ev_buf_reset, pop pc. It exists
 *           because the two initialisers are called as a pair and the buffer
 *           one needs no arguments of its own.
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
#include "sdk_ev_buffer.h"
#include "sdk_string.h"
#include "ev_init.h"
#include "sdk_ev_timer.h"       /* ev_timer, 171 words */

/* Clear the whole ev_timer table (0xf0c0). */
void ev_timer_init(void)
{
	memset(&ev_timer, 0, sizeof(ev_timer));
}

/* Reset the event buffer pool (0xee18); called as a pair with ev_timer_init. */
void ev_buf_init(void)
{
	ev_buf_reset();
}
