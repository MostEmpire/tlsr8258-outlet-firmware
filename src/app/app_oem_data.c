/* Length-prefixed ZCL manufacturer/model pairs from the original initializer.
 * The service gesture reads 24 bytes from the start or 13 bytes from +16.
 * Preserve these original ranges even though each visible pair needs 15 bytes. */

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
#include "app_oem.h"

u8 appDefaultOemStrings[15] = {
	7, 'Z', 'b', 'e', 'a', 'c', 'o', 'n', 6, 'T', 'S', '0', '1', '1', 'F'
};
u8 appOemStringsTuya[32] = {
	7, 'Z', 'b', 'e', 'a', 'c', 'o', 'n', 6, 'T', 'S', '0', '1', '1', 'F', 0,
	7, 'Z', 'b', 'e', 'a', 'c', 'o', 'n', 6, 'T', 'S', '0', '1', '1', 'F', 0
};
