/*
 * app_time_util.c -- calendar arithmetic.
 *
 * The day-of-week formula, in the form the firmware uses it. January and
 * February are counted as months 13 and 14 of the previous year, which is what
 * lets one expression cover the leap-year correction, and the result is
 * returned as 1..7 rather than 0..6.
 *
 * The three divisions by 4, -100 and 400 are the Gregorian leap rule. Dividing
 * by -100 rather than subtracting the quotient is the same thing for a positive
 * year, and it is what the firmware does.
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
#include "app_time.h"

/* The day of the week of a Gregorian date, 1 = Monday .. 7 = Sunday. */
int app_dayOfWeek(int year, int month, int day)
{
	int w;

	if(month == 1 || month == 2){
		month += 12;
		year -= 1;
	}

	w = year + day
	    + month * 2
	    + year / 4
	    + year / -100
	    + year / 400
	    + (month + 1) * 3 / 5;

	return w % 7 + 1;
}
