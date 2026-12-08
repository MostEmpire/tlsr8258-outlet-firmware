/* Original BSS objects. app_scheduleInit loads the persisted 70/66/2-byte
 * records and installs callbacks; the calendar activates alternating mode.
 * In particular phaseIsOn is zero at boot, and set to one when a window starts. */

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
#include "app_schedule.h"

appScheduleCfg_t appScheduleCfg __attribute__((aligned(4)));
appAlternatingState_t appAlternatingState __attribute__((aligned(4)));
