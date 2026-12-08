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

#ifndef APP_BASE64_H
#define APP_BASE64_H
#include "fw.h"

/* The range appBase64DecodeTable covers. */
#define B64_FIRST '+'
#define B64_LAST  'z'

/* app_tables.c: the standard alphabet, indexed by app_base64Encode. */
extern const char appBase64Alphabet[];
/* app_base64.c: its inverse, indexed by `c - B64_FIRST'. */
extern const s32 appBase64DecodeTable[B64_LAST - B64_FIRST + 1];

u32 app_base64Encode(char *out, const u8 *in, u32 len);
s32 app_base64Decode(u8 *out, const u8 *in, u32 len);

#endif
