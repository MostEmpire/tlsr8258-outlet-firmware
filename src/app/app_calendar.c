/*
 * app_calendar.c -- keeping local time, and the countdown that runs off it.
 *
 * The outlet has no clock of its own. It learns the time by reading the Time
 * cluster's LocalTime attribute from the coordinator, and everything dated --
 * the daily schedule windows, the alternating windows -- is derived from that
 * one u32 by app_calendarUpdateCb.
 *
 * Two software timers are started the moment a reading arrives, and starting
 * them here rather than at boot is what makes the schedule dormant until the
 * device actually knows what time it is:
 *
 *   appTimeTimer      every second, advancing zclTime_local_time
 *   appCalendarTimer  every minute, running the schedule scan
 *
 * The countdown below is a different feature that happens to share the file
 * because it shares the block: it is the one-shot "turn off in N seconds" set
 * by cluster 0xE000 command 0xFB.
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
#include "sdk_drv_hw.h"
#include "sdk_string.h"
#include "app_persistence.h"
#include "app_attributes.h"
#include "app_timers.h"

#include "sw_timer.h"
#include "app_schedule.h"
#include "sdk_zcl_clusters.h"     /* ZCL_ATTRID_LOCAL_TIME */

#define TIME_TICK_MS       1000
#define CALENDAR_TICK_MS   60000

/* Hours in a year, and in the four-year cycle the epoch is counted in. */
#define HOURS_PER_COMMON_YEAR   8760
#define HOURS_PER_LEAP_YEAR     8784
#define HOURS_PER_4_YEARS      35064
#define MINUTES_PER_DAY         1440

/* The epoch is 2000-01-01, as the Zigbee Time cluster defines it. */
#define EPOCH_YEAR              2000

/* The day of the year February 29 falls on: 31 + 29. */
#define LEAP_DAY_OF_YEAR          60

/* How long the alternating timer waits before its first phase. */
#define ALT_START_DELAY_MS       100

/* The state a window is in this minute. */
#define WINDOW_OUTSIDE   0
#define WINDOW_AT_START  1
#define WINDOW_INSIDE    2
#define WINDOW_AT_END    3


/*
 * Narrower than the definition in app_time_util.c, which takes and returns
 * `int', and deliberately so. tools/protos.py flags the disagreement; widening
 * this prototype to match takes app_calendarUpdateCb from 976 bytes and 835
 * differing to 980 and 881, so the original source had the same mismatch and
 * reproducing it is part of reproducing the image. The narrow form is also what
 * the values are: a year, a month and a day. So this is the one per-unit
 * declaration this unit keeps, and it does not include app_time.h, which
 * carries the definition's signature.
 */
u8   app_dayOfWeek(u16 year, u8 month, u8 day);

/*
 * The Time cluster read response. The coordinator answers a read of LocalTime
 * with one of these per attribute; anything else is ignored.
 *
 * The value arrives as four bytes rather than a u32 because the ZCL layer hands
 * back a pointer into the frame, which is not aligned. dataType is passed but
 * not looked at -- the attribute ID is enough to know the width.
 */
void app_timeReadRspCb(u16 attrId, u8 dataType, u8 *data)
{
	if(attrId != ZCL_ATTRID_LOCAL_TIME){
		return;
	}

	zclTime_local_time = data[0] | (data[1] << 8) |
	                     (data[2] << 16) | (data[3] << 24);

	swTimerStart(&appTimeTimer, TIME_TICK_MS);
	swTimerStart(&appCalendarTimer, CALENDAR_TICK_MS);
}

/*
 * Re-arms the countdown whenever the output changes. Switching off always
 * cancels it, and switching on only restarts it if a countdown is actually
 * configured -- a stored zero means the feature is off, not "expire at once".
 */
void app_onOffTimerUpdate(u8 on)
{
	swTimerStop(&appCountdownTimer);

	if(on && appScheduleCfg.countdownSeconds != 0){
		swTimerStart(&appCountdownTimer,
		             appScheduleCfg.countdownSeconds * 1000);
	}
}

/*
 * The minute tick, driven by appCalendarTimer once local time is known.
 *
 * It turns zclTime_local_time into a date, then walks both tables looking for a
 * window that starts, contains or ends this minute. Only the first entry that
 * matches is acted on -- every path that does something leaves its loop.
 *
 * The leap-year rule is `year & 3', exact from 2000 to 2099 and wrong in 2100.
 * That is the original's arithmetic and it is kept.
 *
 * Parked at 835 of 976. The shape is right -- 466 instructions against the
 * firmware's 468, and the opening runs instruction for instruction once the
 * read of zclTime_local_time is put ahead of the table copy. What is left is
 * register allocation: the firmware keeps the minute in r10 and the hour count
 * in r5 where this build picks r8 and r4, and that one choice re-colours
 * everything downstream. The one real codegen difference is the year, where
 * the firmware computes (cycles << 18) + (2000 << 16) >> 16 and this build
 * folds the constant to (cycles + 500) << 18 >> 16 -- one instruction shorter,
 * so GCC will not be talked out of it from the source side.
 *
 * ROUND 587: 948 bytes, the image's size (was 980), with the image's call
 * counts -- five __umodsi3 and four __udivsi3, two fewer of each. The year
 * loop is one length test per year (the year's length picked first); with a
 * break in each arm GCC's VRP jump threading copied the hour/day division
 * block into both exits, which is where the two extra calls and 32 bytes
 * were. Differing bytes are 809 (757 before, at the wrong size): register
 * allocation still, the year increment being the visible part -- the image
 * forms year+1 in each arm ahead of the compare and keeps the old year in r7.
 * Measured at 948 as well: `for(;; year++)', the length as a u16, `?:',
 * `>=' with the update in the arm, the increment before the subtraction
 * (807), the modulo before the division (820). The wide app_dayOfWeek
 * prototype is 952 bytes (794).
 *
 * Remaining difference is compiler-only (round 590): (c<<18)+(250<<19) vs
 * (c+500)<<18, the window state if-converted here where the image branches,
 * and the call-via-r3 stub sitting two bytes earlier (0x12cdc vs 0x12cde).
 */
s32 app_calendarUpdateCb(void *timer)
{
	u8  monthDays[12];
	u32 localTime;
	u32 totalMinutes;
	u32 totalHours;
	u32 hoursIntoYear;
	u32 daysIntoYear;
	u32 dayOfYear;
	u16 year;
	u16 minuteOfDay;
	u16 windowLength;
	u16 seed;
	u8  minute;
	u8  hourOfDay;
	u8  month;
	u8  dayOfMonth;
	u8  leapRemainder;
	u8  weekday;
	u8  dayBit;
	u8  state;
	int i;
	int j;

	/* Read before the table copy, as the firmware does. */
	localTime = zclTime_local_time;
	memcpy(monthDays, daysPerMonth, sizeof(monthDays));

	totalMinutes = localTime / 60;
	minute       = totalMinutes % 60;
	totalHours   = totalMinutes / 60;

	year          = EPOCH_YEAR + 4 * (totalHours / HOURS_PER_4_YEARS);
	hoursIntoYear = totalHours % HOURS_PER_4_YEARS;

	/*
	 * One test per year, against that year's length: written with a break
	 * in each arm, GCC's jump threading copies the day-of-year division into
	 * both loop exits (two more divisions and 32 bytes than the image).
	 */
	for(;;){
		u32 yearHours;

		leapRemainder = year & 3;
		if(leapRemainder != 0){
			yearHours = HOURS_PER_COMMON_YEAR;
		}else{
			yearHours = HOURS_PER_LEAP_YEAR;
		}
		if(hoursIntoYear < yearHours){
			break;
		}
		hoursIntoYear -= yearHours;
		year++;
	}

	/*
	 * Divided once and reused. The quotient was computed twice, in two
	 * branches, which is a redundancy in the source whatever the compiler
	 * does with it -- and round 185 hoped it was also the reason this build
	 * makes two more __udivsi3/__umodsi3 calls than the image. It is not:
	 * the call count is unchanged at eleven against nine, so GCC was already
	 * sharing it and the 78 fewer differing bytes this change buys come from
	 * register allocation moving, not from the division going away. Kept for
	 * the redundancy, not for the number. (The two extra calls were the
	 * jump-threaded copy of this block, gone with the one-test year loop
	 * above -- round 587.)
	 */
	daysIntoYear = hoursIntoYear / 24;
	hourOfDay    = hoursIntoYear % 24;
	dayOfYear    = daysIntoYear + 1;

	if(leapRemainder == 0){
		if(dayOfYear > LEAP_DAY_OF_YEAR){
			/* Past February 29, so the common-year table is a day
			 * ahead: step back and let the loop below run normally. */
			dayOfYear = daysIntoYear;
		}else if(dayOfYear == LEAP_DAY_OF_YEAR){
			/*
			 * February 29 itself. The month handed on is 1, not 2,
			 * so app_dayOfWeek answers for January 29 -- the
			 * original firmware's bug, reproduced deliberately. It
			 * only bites on a leap day, which is how it survived.
			 */
			dayOfMonth = 29;
			month      = 1;
			goto haveDate;
		}
	}

	month = 1;
	while(dayOfYear > monthDays[month - 1]){
		dayOfYear -= monthDays[month - 1];
		month++;
	}
	dayOfMonth = dayOfYear;

haveDate:
	weekday = app_dayOfWeek(year, month, dayOfMonth);

	/* app_dayOfWeek answers 1 = Monday .. 7 = Sunday, and the masks put
	 * Sunday in bit 0, so Sunday folds down to zero. */
	dayBit = 0;
	if(weekday != 7){
		dayBit = weekday;
	}
	dayBit = 1 << dayBit;

	minuteOfDay = hourOfDay * 60 + minute;

	for(i = 0; i < SCHEDULE_ENTRIES; i++){
		appScheduleEntry_t *e = &appScheduleCfg.schedule[i];

		if(e->used == 0){
			continue;
		}
		if(e->enabled == 0){
			continue;
		}

		if(e->weekdayMask != 0 && (e->weekdayMask & dayBit) == 0){
			state = WINDOW_OUTSIDE;
		}else if(minuteOfDay == e->endMinuteOfDay){
			state = WINDOW_AT_END;
		}else if(minuteOfDay == e->startMinuteOfDay){
			state = WINDOW_AT_START;
		}else if(e->startMinuteOfDay >= e->endMinuteOfDay){
			/* Runs across midnight. */
			if(minuteOfDay >= e->startMinuteOfDay ||
			   e->endMinuteOfDay >= minuteOfDay){
				state = WINDOW_INSIDE;
			}else{
				state = WINDOW_OUTSIDE;
			}
		}else if(minuteOfDay < e->endMinuteOfDay &&
		         e->startMinuteOfDay < minuteOfDay){
			state = WINDOW_INSIDE;
		}else{
			state = WINDOW_OUTSIDE;
		}

		/*
		 * The countdowns advance for every entry examined, not only for
		 * one that matches, so several switched-on entries advance them
		 * several times a minute. That is the original's behaviour.
		 */
		if(appScheduleCfg.randomStartCountdown != 0){
			appScheduleCfg.randomStartCountdown--;
			if(appScheduleCfg.randomStartCountdown == 0){
				appScheduleCfg.onApply(1);
			}
		}else if(appScheduleCfg.randomStopCountdown != 0){
			appScheduleCfg.randomStopCountdown--;
			if(appScheduleCfg.randomStopCountdown == 0){
				appScheduleCfg.onApply(0);
			}
		}

		if(state == WINDOW_OUTSIDE){
			continue;
		}

		if(state == WINDOW_AT_END){
			/* An entry with no weekday mask runs once and retires. */
			if(e->weekdayMask == 0){
				e->enabled = 0;
				app_scheduleBuildReport();
				app_scheduleCfgSaveToNv();
			}
			appScheduleCfg.windowLatched = 0;
			break;
		}

		if(appScheduleCfg.windowLatched == 1){
			break;
		}
		appScheduleCfg.windowLatched = 1;

		seed = drv_u32Rand();
		if(e->endMinuteOfDay < e->startMinuteOfDay){
			windowLength = e->endMinuteOfDay + MINUTES_PER_DAY -
			               e->startMinuteOfDay;
		}else{
			windowLength = e->endMinuteOfDay - e->startMinuteOfDay;
		}

		appScheduleCfg.randomStartCountdown = seed % windowLength;
		if(appScheduleCfg.randomStartCountdown == 0){
			appScheduleCfg.randomStartCountdown = 1;
			appScheduleCfg.randomStopCountdown  = 2;
		}else{
			windowLength = seed % appScheduleCfg.randomStartCountdown;
			if(windowLength == 0){
				windowLength = 2;
			}
			appScheduleCfg.randomStopCountdown = windowLength;
		}
		break;
	}

	for(j = 0; j < ALTERNATING_ENTRIES; j++){
		appAlternatingEntry_t *a = &appScheduleCfg.alternating[j];

		if(a->used == 0){
			continue;
		}
		if(a->enabled == 0){
			continue;
		}
		if(a->weekdayMask != 0 && (a->weekdayMask & dayBit) == 0){
			continue;
		}

		if(minuteOfDay == a->endMinuteOfDay){
			if(a->weekdayMask == 0){
				a->enabled = 0;
				app_alternatingBuildReport();
				app_calendarCfgSaveToNv();
			}
			swTimerStop(&appAlternatingSwTimer);
			appScheduleCfg.windowLatched = 0;
			appScheduleCfg.onSet(0);
			return 0;
		}

		if(minuteOfDay != a->startMinuteOfDay){
			if(a->startMinuteOfDay >= a->endMinuteOfDay){
				if(minuteOfDay < a->startMinuteOfDay &&
				   a->endMinuteOfDay < minuteOfDay){
					continue;
				}
			}else{
				if(minuteOfDay >= a->endMinuteOfDay){
					continue;
				}
				if(a->startMinuteOfDay >= minuteOfDay){
					continue;
				}
			}
		}

		if(appScheduleCfg.windowLatched == 1){
			return 0;
		}
		appScheduleCfg.windowLatched = 1;

		appAlternatingState.onDurationMs  = a->onDurationMin * 60000;
		appAlternatingState.offDurationMs = a->offDurationMin * 60000;
		appAlternatingState.phaseIsOn     = 1;
		swTimerStart(&appAlternatingSwTimer, ALT_START_DELAY_MS);
		return 0;
	}

	return 0;
}
