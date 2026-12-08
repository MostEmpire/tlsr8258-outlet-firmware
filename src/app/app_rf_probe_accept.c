/*
 * app_rf_probe_accept.c -- what happens when the production jig answers.
 *
 * Empty in this build. It is a real function rather than nothing at all because
 * app_rfProbeTimeoutCb calls it, and it has to be its own translation unit for
 * the same reason: with the body visible GCC would inline the emptiness and the
 * call would disappear.
 *
 * The argument is always zero at the one call site.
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
#include "app_rf.h"

/* The jig's answer was heard. Does nothing in this build. */
void app_rfProbeAccepted(u8 arg)
{
}
