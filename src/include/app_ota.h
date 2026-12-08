/* SDK ota.h's public record layouts, shared with the application's definitions. */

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
#ifndef APP_OTA_H
#define APP_OTA_H
#include "fw.h"

typedef struct {
	u32 fileVer;
	u32 totalImageSize;
	u16 imageType;
	u16 manufacturerCode;
} appOtaPreamble_t;

typedef struct {
	void (*processMsgCbFunc)(u8 evt, u8 status);
} appOtaCallbacks_t;

extern appOtaPreamble_t appOtaPreamble;
extern appOtaCallbacks_t appOtaCb;
void app_otaProcessMsgCb(u8 evt, u8 status);

#endif
