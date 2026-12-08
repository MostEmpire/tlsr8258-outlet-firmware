/*
 * app_state.h -- the 56-byte application state block at 0x847904.
 *
 * The source owns the 56-byte slot between the aligned appMeterTimer slot and
 * appTimeSyncTimer at 0x84793c. Original accesses through one base establish
 * fields through +54; byte +55 may have been linker padding rather than a
 * member of the original type. It remains an explicit unused tail here.
 *
 * Four original functions reference this block. Their accesses cover only +2,
 * +3, +4..19 and the low two bits of +54, and no pointer into the block escapes.
 * Other bytes/bits have no observed role in this firmware and remain unused.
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
#ifndef APP_STATE_H
#define APP_STATE_H

#include "fw.h"
#include "zb_storage.h"   /* SEC_KEY_LEN */
#include "sdk_ss.h"             /* SS_UNIQUE_LINK_KEY */

typedef struct {
	u8 unusedHeader[2];    /* +0..1, untouched by the four users */
	u8 savePending;         /* +2  raised by appAttrsSaveRequest        */
	u8 linkKeyType;         /* +3  SS_UNIQUE_LINK_KEY once a code loads */
	u8 linkKey[SEC_KEY_LEN];/* +4  derived from the install code        */
	u8 unusedAfterLinkKey[34]; /* +20..53; no inferred extra key records */
	/*
	 * Set together by user_init when a pre-install code is present. They
	 * are bitfields rather than a flags byte, and that is not a stylistic
	 * choice: the firmware sets bit 0 and bit 1 in two separate
	 * read-modify-writes, which is what GCC emits for two bitfield
	 * assignments and not what it emits for `x |= 1; x |= 2;' -- that folds
	 * to a single `|= 3'. Writing them as bitfields is what made user_init
	 * match byte for byte. What they select is not established.
	 */
	struct {
		u8 installCodeFlag0 : 1; /* both flags set after successful key derivation */
		u8 installCodeFlag1 : 1; /* distinct downstream roles are not established */
		u8 unusedBits : 6;
	} commissionFlags;      /* +54 */
	u8 unusedTail;          /* +55, possibly original linker padding */
} appState_t;               /* 56 */

extern appState_t appState __attribute__((aligned(4)));   /* 0x847904 */
extern const u8 invalidInstallCode[SEC_KEY_LEN] __attribute__((aligned(4)));

#endif /* APP_STATE_H */
