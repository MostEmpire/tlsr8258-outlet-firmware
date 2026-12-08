/*
 * app_schedule.h -- the schedule tables, shared by the code that fills them and
 * the code that acts on them.
 *
 * app_schedule.c owns the tables at start-up and turns them into reports;
 * app_calendar.c walks them once a minute against the current date. Both need
 * the exact layout, and the layout is pinned by the three NV reads in
 * app_scheduleInit -- item 0xC1 is 70 bytes at offset 0, 0xC2 is 66 bytes at
 * offset 70, 0xC3 is 2 bytes at offset 136.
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
#ifndef APP_SCHEDULE_H
#define APP_SCHEDULE_H
#include "fw.h"

#define SCHEDULE_ENTRIES     10
#define ALTERNATING_ENTRIES   6

/* The three NV items, all in module 3 (NV_MODULE_ZCL, which the application
 * state of app_nv.c shares). Until round 583 the second was also called
 * NV_ITEM_CALENDAR, a name app_schedule_nv.c had already shown wrong. */
#define NV_ITEM_SCHEDULE     0xC1
#define NV_ITEM_ALTERNATING  0xC2
#define NV_ITEM_SECONDS      0xC3

/*
 * A daily window. Read in round 76 from the scan at 0x1292c, which compares
 * both u16 against the current minute of the day and tests +4 as a bitmask
 * against 1 << dayOfWeek. A window whose end is below its start runs across
 * midnight, and the scan handles that case separately.
 *
 * Two bytes gate the entry and both must be non-zero: `used` says the slot
 * holds an entry at all, `enabled` says it should act. The report emits them
 * in the order [enabled][weekdayMask], which is why they looked interchangeable
 * from the report alone.
 */
typedef struct {
	u16 startMinuteOfDay;   /* +0 */
	u16 endMinuteOfDay;     /* +2 */
	u8  weekdayMask;        /* +4  bit 0 = Sunday, as app_dayOfWeek returns */
	u8  enabled;            /* +5 */
	u8  used;               /* +6 */
} appScheduleEntry_t;       /* 7 */

/*
 * Eleven bytes, filled from ten-byte records by cluster 0xE000 command 0xF8.
 * The same daily window as a schedule entry, followed by the two durations that
 * make it alternate: inside the window the output cycles on for one and off for
 * the other. The scan converts both to milliseconds as minutes * 60000 and
 * hands them to appAlternatingState, so the units are minutes here.
 *
 * The countdown proper is the single u16 below, set by command 0xFB.
 */
typedef struct {
	u16 startMinuteOfDay;   /* +0 */
	u16 endMinuteOfDay;     /* +2 */
	u16 onDurationMin;      /* +4 */
	u16 offDurationMin;     /* +6 */
	u8  weekdayMask;        /* +8 */
	u8  enabled;            /* +9 */
	u8  used;               /* +10 */
} appAlternatingEntry_t;    /* 11 */

typedef struct {
	appScheduleEntry_t schedule[SCHEDULE_ENTRIES];    /* +0   item 0xC1 */
	appAlternatingEntry_t alternating[ALTERNATING_ENTRIES]; /* +70 item 0xC2 */
	u16 countdownSeconds;                             /* +136 item 0xC3,
	                                                   * read by
	                                                   * app_onOffTimerUpdate */
	/*
	 * The three actions app_hwInit supplies, now all identified:
	 * app_onOffApply, app_onOffSetCb and app_onOffTurnOff. onApply takes an
	 * argument -- the schedule tick calls it as onApply(0), and the
	 * definition in app_onoff_hooks.c is app_onOffApply(u8 cmd). A stale
	 * (void) prototype in app_hw_init.c disagreed until round 76.
	 */
	void (*onApply)(u8 cmd);    /* +138 */
	void (*onSet)(u8 cmd);      /* +142 */
	void (*onTurnOff)(void);    /* +146 */
	/*
	 * Two countdowns in ticks, seeded by the schedule scan from
	 * drv_u32Rand() reduced modulo the length of the matched window -- this
	 * is what makes a schedule fire at a random moment inside its window
	 * rather than on the minute. The scan decrements whichever is running;
	 * when randomStartCountdown reaches zero the output is driven, and when
	 * randomStopCountdown reaches zero onApply(0) runs.
	 */
	u16 randomStartCountdown;   /* +150 */
	u16 randomStopCountdown;    /* +152 */
	/* Latches the window so it is acted on once, not on every tick. */
	u8  windowLatched;          /* +154 */
} appScheduleCfg_t;

extern appScheduleCfg_t appScheduleCfg __attribute__((aligned(4)));

/*
 * Alternating mode's runtime state, which is not a timer despite where it sits
 * in memory: appAlternatingSwTimer immediately below it is the timer, and this
 * is what the callback reads. The two durations are written by the schedule
 * scan as minutes * 60000, so they are already the millisecond delays the
 * callback hands back. The calendar sets the phase byte to 1 when activating
 * a window, so alternating mode begins switched on; BSS starts zeroed at boot.
 */
typedef struct {
	u32 onDurationMs;    /* +0 */
	u32 offDurationMs;   /* +4 */
	u8  phaseIsOn;       /* +8 */
} appAlternatingState_t;

extern appAlternatingState_t appAlternatingState __attribute__((aligned(4)));

/* app_schedule.c */
void app_scheduleBuildReport(void);
void app_alternatingBuildReport(void);
s32  app_alternatingTimerCb(void *timer);   /* swTimerTab callback */

/* app_calendar.c */
/* app_tables.c: 12 bytes of constant table at 0x2d500, copied to the stack so
 * the leap-year path can call February 29 days without disturbing the
 * original. app_calendar.c, the one reader, sees it 4-aligned. */
extern const u8 daysPerMonth[12] __attribute__((aligned(4)));
s32  app_calendarUpdateCb(void *timer);     /* swTimerTab callback */
void app_onOffTimerUpdate(u8 on);
void app_timeReadRspCb(u16 attrId, u8 dataType, u8 *data);

/* app_schedule.c: register the three on/off hooks the schedule drives. */
void app_scheduleInit(void (*onApply)(u8 cmd), void (*onSet)(u8 cmd),
                      void (*onTurnOff)(void));

#endif /* APP_SCHEDULE_H */
