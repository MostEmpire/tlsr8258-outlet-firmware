/* Source-owned button/LED state, initialized by app_hwInit after BSS clear. */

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
#include "app_button.h"
#include "app_output.h"


appButton_t appButton[1] __attribute__((aligned(4)));
appBlinkChannel_t appBlinkChannels[2] __attribute__((aligned(4)));
u8 appButtonClickCount __attribute__((aligned(4)));

/* The callback consumes u16 seconds, though the sampler's counter is a byte.
 * Values are zero-extended at the call, matching the original instruction flow. */
appButtonCallbacks_t appButtonCallbacks __attribute__((aligned(4))) = {
	app_buttonClickTimerStop,
	app_buttonClickCounted,
	app_buttonOnShortPress,
	app_buttonOnLongPress,
	app_buttonOnHoldThreshold,
	app_buttonOnHoldTick,
};
