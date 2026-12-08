/*
 * app_oem_name.c -- is the stored manufacturer name one of Tuya's?
 *
 * Kept in its own translation unit: app_buttonOnHoldTick calls it, and a
 * function this small is inlined wherever it is visible.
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
#include "app_oem.h"
#include "sdk_string.h"


/*
 * Is the stored manufacturer name one of Tuya's? Their names are sixteen
 * characters and begin "_TZ", and that is exactly what this checks -- the
 * length byte and the first three characters, nothing more.
 *
 * The __builtin_expect is load-bearing and it is what finally reproduced this
 * function. Everything about the code was already right; what differed was
 * where GCC put the default-copy block. The firmware falls straight into it and
 * branches past it on the other path -- one branch. Left alone, GCC moves the
 * block to the end of the function, which costs a second branch to get there
 * and a third to come back: exactly the four bytes this was over by. The three
 * early `return 0's are what tip its block-ordering heuristic, so telling it
 * which way the load usually goes puts the block back.
 *
 * Tried first and rejected: collapsing the four checks into one && chain (84
 * bytes, worse), and four other spellings of the load test.
 */
u8 app_oemNameIsTuya(void)
{
	u8 buf[OEM_BUF_LEN];

	memset(buf, 0, OEM_BUF_LEN);

	if(likely(app_oemInfoLoad(buf, OEM_BUF_LEN) == 0)){
		memcpy(buf, appDefaultOemStrings, OEM_DEFAULT_LEN);
	}

	if(buf[0] != 16){
		return 0;
	}
	if(buf[1] != '_'){
		return 0;
	}
	if(buf[2] != 'T'){
		return 0;
	}
	return buf[3] == 'Z';
}

