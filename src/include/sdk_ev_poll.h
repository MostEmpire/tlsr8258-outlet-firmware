/*
 * sdk_ev_poll.h -- the SDK's main-loop poll hooks, proj/os/ev_poll.h:61, :70
 * and :79, defined in proj/os/ev_poll.c:61, :74 and :86.
 *
 * The poll id is an ev_poll_e, which the application's app_cfg.h enumerates
 * (EV_POLL_ED_DETECT = 0 ... EV_POLL_IDLE ...); under -fshort-enums that is
 * one byte, spelled u8 here.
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
#ifndef SDK_EV_POLL_H
#define SDK_EV_POLL_H
#include "fw.h"
#include "drv_callbacks.h"      /* ev_poll_callback_t */

/* app_cfg.h's ev_poll_e: the energy-detect poll, the one this firmware names. */
#define EV_POLL_ED_DETECT   0

void ev_on_poll(u8 e, ev_poll_callback_t cb);           /* :61 */
void ev_enable_poll(u8 e);                              /* :70 */
void ev_disable_poll(u8 e);                             /* :79 */

#endif
