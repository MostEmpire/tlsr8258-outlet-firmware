/*
 * app_schedule.c -- bringing the schedule tables up at start-up.
 *
 * app_scheduleInit is where the whole of appScheduleCfg gets its shape, and the
 * three NV reads at the end confirm the layout exactly: item 0xC1 is 70 bytes
 * at offset 0, item 0xC2 is 66 bytes at offset 70, item 0xC3 is 2 bytes at
 * offset 136. Those are ten seven-byte entries, six eleven-byte entries and one
 * u16, and the clearing loops above them land on 6, 13, ... 69 and on 80, 91,
 * ... 135 -- the last byte of each entry in both tables. Nothing is guessed.
 *
 * Every entry is cleared before the read so that a short or failed read leaves
 * unused entries marked unused rather than holding whatever was in RAM.
 *
 * 8 of 192 bytes still differ, and only in when the address of `record' is
 * materialised -- the firmware computes it before loading the scratch base,
 * this build after. The stores themselves are in the right order. Tried:
 * naming the array through a pointer, moving the base load after the first
 * store, and sizes 3, 4 and 8 for the array (3 and 4 give the same 8 bytes, 8
 * gives 10). Public for source linking since round 545.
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
#include "sdk_drv_nv.h"
#include "app_attributes.h"
#include "app_base64.h"
#include "app_schedule.h"


#define ALT_REPORT_LEN          84
#define ALT_REPORT_OFFSET       87
/*
 * 727, the literal at 0x12554: 64 entries of 10 bytes after offset 87. Until
 * round 577 this read 407, the schedule report's end (its own literal, 0x197),
 * which capped the alternating report at 32 entries.
 */
#define ALT_REPORT_END         727
#define ALT_REPORT_ENTRY        10

#define SCHEDULE_REPORT_LEN     20
#define SCHEDULE_REPORT_OFFSET  23
#define SCHEDULE_REPORT_END     407
#define SCHEDULE_REPORT_ENTRY    6


/*
 * Driven by appAlternatingSwTimer. A software timer callback returns the delay
 * until it should run again, so this drives the output to the current phase,
 * answers with that phase's duration, and flips the phase for next time.
 *
 * The zero check is what keeps a half-configured entry from spinning: a
 * duration of zero would ask to be re-run immediately, so it becomes one
 * second instead.
 *
 * appScheduleCfg.onSet is loaded as two halfwords because the structure is
 * packed and +142 is not a multiple of four.
 */
s32 app_alternatingTimerCb(void *timer)
{
	s32 nextDelayMs;

	appScheduleCfg.onSet(appAlternatingState.phaseIsOn);

	if(appAlternatingState.phaseIsOn){
		nextDelayMs = appAlternatingState.onDurationMs;
	}else{
		nextDelayMs = appAlternatingState.offDurationMs;
	}
	if(nextDelayMs == 0){
		nextDelayMs = 1000;
	}

	appAlternatingState.phaseIsOn = (appAlternatingState.phaseIsOn == 0);
	return nextDelayMs;
}

/*
 * The Time cluster's LocalTime attribute is the first four bytes of a larger
 * scratch area -- the ZCL table points at it, and the code addresses the rest
 * from the same base. Byte 4 is a payload length and byte 5 begins the payload.
 */


/*
 * The same for the alternating table, into its own part of the scratch area.
 *
 * Ten bytes per entry rather than six, and four big-endian u16 rather than two,
 * but the shape is identical: a two-byte header at offset 85 giving the record
 * size, entries after it, and the payload length written into offset 84 last.
 * The record is exactly what command 0xF8 parses, field for field.
 *
 * Not byte-exact: 148 of 204, and the same class as its sibling. Both sides have
 * 102 instructions. What differs is addressing: the header offsets 84, 85 and 86
 * exceed the 5-bit immediate a byte store allows, and the firmware keeps the
 * base in a high register and puts the offset in another, while this build adds
 * the offset into a pointer and stores at [r, #0]. That is a codegen choice, not
 * a spelling. Public for source linking since round 545.
 *
 * Round 587: the schedule report's changes applied here (u8 counter, the
 * header bytes through the struct fields, `out - &buf[84] - 1') give 212
 * bytes against the image's 208, alignment 0.80, worse in bytes; not kept.
 * The induction-variable choice is the same consider-all-candidates effect
 * as app_scheduleBuildReport's (49 candidates here).
 *
 * Remaining difference is compiler-only (round 590): addressing of offsets
 * 84..87 and the `out == end' exit rewritten by GCC as `i == 63'.
 */
void app_alternatingBuildReport(void)
{
	u8 *buf = (u8 *)&appTimeTuyaStorage;
	u8 *out = &buf[ALT_REPORT_OFFSET];
	u8 *end = &buf[ALT_REPORT_END];
	u16 v;
	int i = 0;

	buf[ALT_REPORT_LEN] = 0;
	buf[ALT_REPORT_LEN + 1] = 0;
	buf[ALT_REPORT_LEN + 2] = ALT_REPORT_ENTRY;

	while(appScheduleCfg.alternating[i].used != 0){
		out[0] = appScheduleCfg.alternating[i].enabled;
		out[1] = appScheduleCfg.alternating[i].weekdayMask;

		v = appScheduleCfg.alternating[i].startMinuteOfDay;
		out[2] = v >> 8;
		out[3] = v;

		v = appScheduleCfg.alternating[i].endMinuteOfDay;
		out[4] = v >> 8;
		out[5] = v;

		v = appScheduleCfg.alternating[i].onDurationMin;
		out[6] = v >> 8;
		out[7] = v;

		v = appScheduleCfg.alternating[i].offDurationMin;
		out[8] = v >> 8;
		out[9] = v;

		out += ALT_REPORT_ENTRY;
		i++;
		if(out == end){
			break;
		}
	}

	buf[ALT_REPORT_LEN] = out - &buf[ALT_REPORT_LEN + 1];
}

/*
 * Serialise the schedule table into the scratch area.
 *
 * The payload starts at offset 21 with a two-byte header -- 0 then 6, the size
 * of one serialised entry -- and each used entry contributes six bytes: its two
 * single-byte fields in reverse order, then its two u16 big-endian. Offset 20
 * holds the payload length, written last.
 *
 * The walk stops at the first unused entry, so the table is treated as a dense
 * prefix rather than a sparse array. It also stops if the scratch area fills,
 * which is what bounds it -- the buffer holds 64 entries, far more than the ten
 * the table has.
 *
 * Round 113 wrote the loop the way the firmware reads -- a walking pointer to
 * `used' with the two single-byte fields as p[-1] and p[-2], carried alongside
 * the index for the u16 -- and GCC produced byte-for-byte the same code as
 * indexing does. So that distinction is invisible at this optimisation level and
 * cannot be what differs; the induction variables below are chosen by GCC, not
 * by the source. Reverted, because indexing reads more clearly.
 *
 * Not byte-exact: 116 of 144, with the same instruction count on both sides.
 * Two induction-variable choices differ. The firmware keeps a walking pointer
 * to the `used' byte and reads the two single-byte fields as p[-1] and p[-2]
 * while indexing the table for the two u16; this build reads all four from the
 * indexed entry. And the firmware compares the output pointer against the end
 * of the buffer where this build, having noticed that both are affine in the
 * index, compares the index against 63 instead. Writing the loop with an entry
 * pointer alone drops the index entirely and comes out 40 bytes short, so the
 * source really does carry both. Public for source linking since round 545.
 */
/*
 * NEAR MISS (round 587): 140 bytes against the image's 144; was 124. Three
 * of the round-206 "the vendor's compiler did less" items were source after
 * all:
 *
 *   * the loop bound. With an `int' counter GCC rewrites `out == end' into
 *     `i == 63'; a u8 counter (64 iterations at most, so never wraps) cannot
 *     carry that exit and the image's pointer comparison comes back.
 *   * the length. `out - &buf[20] - 1' is the image's `~(buf + 20) + out'
 *     (`tmovns' is move-NOT); `out - &buf[21]' is a plain subtraction.
 *   * the header bytes are stored through the struct fields, not through
 *     buf[20..22]: through buf, FRE shares `buf + 20' between the first store
 *     and the length, and that hoisted address costs a second high register.
 *
 * What is left is the induction variable for the three byte fields. The
 * image walks a pointer to `used' and reads `[r2-1]', `[r2-2]' (two extra
 * `tsubs', the missing 4 bytes); this build walks the entry base and reads
 * `[r2,#5]', `[r2,#4]', `[r2,#6]'. Measured with -fdump-tree-ivopts-details:
 * this loop has 41 ivopts candidates, over the 30 at which GCC stops pricing
 * every candidate against every use, so the `&used' candidate is never priced
 * for the `enabled'/`weekdayMask' uses. With --param
 * iv-consider-all-candidates-bound=100 this exact source gives the image's
 * walk (r5 = r2 - 6 and all). So the original had a loop GCC saw with at most
 * 30 candidates. Not found: a walking `u8 *' to `used' with p[-1]/p[-2], an
 * entry pointer, a local table pointer, `*out++' stores, do/for/while shapes,
 * u16/s8/s16/u32 counters (all 41 or more, or worse code); without
 * ivcanon's countdown IV it would still be 34.
 *
 * Remaining difference is compiler-only (round 590): the induction variable
 * (a pointer to `used' read at [-1]/[-2] vs the entry base at [#5]/[#4]).
 */
void app_scheduleBuildReport(void)
{
	u8 *buf = (u8 *)&appTimeTuyaStorage;
	u8 *out;
	u8 *end;
	u16 v;
	u8 i = 0;

	appTimeTuyaStorage.schedule.length = 0;
	appTimeTuyaStorage.schedule.payload[0] = 0;
	appTimeTuyaStorage.schedule.payload[1] = SCHEDULE_REPORT_ENTRY;

	end = &buf[SCHEDULE_REPORT_END];
	out = &buf[SCHEDULE_REPORT_OFFSET];

	while(appScheduleCfg.schedule[i].used != 0){
		out[0] = appScheduleCfg.schedule[i].enabled;
		out[1] = appScheduleCfg.schedule[i].weekdayMask;

		v = appScheduleCfg.schedule[i].startMinuteOfDay;
		out[2] = v >> 8;
		out[3] = v;

		v = appScheduleCfg.schedule[i].endMinuteOfDay;
		out[4] = v >> 8;
		out[5] = v;

		out += SCHEDULE_REPORT_ENTRY;
		i++;
		if(out == end){
			break;
		}
	}

	buf[SCHEDULE_REPORT_LEN] = out - &buf[SCHEDULE_REPORT_LEN] - 1;
}


/*
 * Remaining difference is compiler-only (round 590): register-only: the same
 * calls, data accesses, constants and decisions; only registers, scheduling or
 * block order differ.
 */
void app_scheduleInit(void (*onApply)(u8 cmd), void (*onSet)(u8 cmd),
                      void (*onTurnOff)(void))
{
	u8 record[4];
	u8 *buf;
	u16 seconds;
	int i;

	appScheduleCfg.onSet = onSet;
	appScheduleCfg.onApply = onApply;
	appScheduleCfg.onTurnOff = onTurnOff;
	appScheduleCfg.windowLatched = 0;

	for(i = 0; i < SCHEDULE_ENTRIES; i++){
		appScheduleCfg.schedule[i].used = 0;
	}
	for(i = 0; i < ALTERNATING_ENTRIES; i++){
		appScheduleCfg.alternating[i].used = 0;
	}
	appScheduleCfg.countdownSeconds = 0;

	nv_flashReadNew(1, NV_MODULE_ZCL, NV_ITEM_ALTERNATING,
	                sizeof(appScheduleCfg.alternating),
	                (u8 *)appScheduleCfg.alternating);
	nv_flashReadNew(1, NV_MODULE_ZCL, NV_ITEM_SCHEDULE,
	                sizeof(appScheduleCfg.schedule),
	                (u8 *)appScheduleCfg.schedule);
	nv_flashReadNew(1, NV_MODULE_ZCL, NV_ITEM_SECONDS,
	                sizeof(appScheduleCfg.countdownSeconds),
	                (u8 *)&appScheduleCfg.countdownSeconds);

	app_scheduleBuildReport();
	app_alternatingBuildReport();

	/* Three bytes, big-endian, base64'd into the scratch area: a flag saying
	 * whether a countdown is set, then the seconds. */
	/* Taken here rather than at the top of the function: held from the start
	 * it costs one more callee-saved register than the firmware uses.
	 *
	 * Round 282 closed the remaining eight bytes as placement. They are one
	 * instruction: the firmware materialises `tadd r1, sp, #4' before it loads
	 * the pool word for this buffer, and this build emits it two instructions
	 * later, after the length byte is stored. Ninety instructions against
	 * ninety with identical multisets, so this is instruction-exact and cannot
	 * be registered.
	 *
	 * What was tried and is inert: three spellings that name the record through
	 * an explicit pointer (assigned, declared first, and initialised at its
	 * declaration) -- GCC propagates the pointer back to the array every time --
	 * and -fno-schedule-insns, -fno-schedule-insns2, -fno-sched-interblock,
	 * -fschedule-insns, -fno-delayed-branch, -fno-reorder-blocks and
	 * -fno-tree-ter. Three statement orderings were measured in round 281 and
	 * are 9, 22 and 24 against this form's 8. Round 585 added, all 8: a
	 * three-byte record, the record declared last, `!seconds', and
	 * sizeof(record) for the length; the two bytes stored low first cost 13,
	 * and naming the countdown echo's fields instead of buf 13 (196 long). */
	buf = (u8 *)&appTimeTuyaStorage;
	buf[4] = 4;
	record[0] = 1;
	seconds = appScheduleCfg.countdownSeconds;
	record[1] = seconds >> 8;
	record[2] = seconds;
	if(seconds == 0){
		record[0] = 0;
	}
	app_base64Encode((char *)&buf[5], record, 3);
}
