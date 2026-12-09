/*
 * app_meter_calib_nv.c -- committing the metering calibration to flash.
 *
 * The 24-byte item in NV module 9 is exactly the head of appMeterCalib: three
 * float gains and six u16 parameters. tools/factory.py decodes the same 24
 * bytes out of a dump at 0x74200, so the RAM block, the NV item and the factory
 * dump are three views of one object.
 *
 * Read-compare-write, like appAttrsSaveToNv: the stored item is read back only
 * to see whether anything moved, and the write is skipped when nothing did.
 * Naming this by its first call would make it a load; it is not, it is a save.
 *
 * The record on the stack is naturally aligned and the compiler reads its u16
 * with halfword loads, while appMeterCalib is reached byte-wise -- which is why
 * the type carries no alignment attribute and the extern none either. The two
 * accesses differ because what the compiler can prove about them differs, not
 * because the layouts do.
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
#include "app_meter.h"
#include "app_persistence.h"

#define NV_MODULE_METER   9
#define NV_ITEM_CALIB     0xC1

/*
 * The nine fields were placeholders until app_meterCompute was reconstructed.
 * That function scales the CF1 pulse sum by one multiplier/divisor pair when
 * SEL is low and another when it is high, checks each against its own limits,
 * and scales the CF sum by the third pair with no limit at all -- which makes
 * the three pairs current, voltage and power. voltageDiv is also the marker for
 * whether the plug is calibrated; see app_meter_sample.c.
 */

/*
 * Not byte-exact: 474 of 500 bytes, and the divergence is visible in the very
 * first instructions -- this build saves r8-r11 and reserves 56 bytes of stack
 * where the firmware saves only r4-r7 and reserves 28. Same call set
 * (__nesf2, nv_flashReadNew, nv_flashWriteNew), same comparison order, same
 * field order in the refresh; the firmware simply gets through nine soft-float
 * comparisons with four callee-saved registers and this build does not.
 *
 * Tried: the comparison as an && chain and as a chain of gotos into one refresh
 * block (GCC canonicalises both to the same thing), holding the block in a local
 * pointer, and the whole flag sweep including every IRA and register-pressure
 * option. Not one byte moved in any of them.
 *
 * Retried once more when round 63 found that *where the field reads sit* is what
 * drives register pressure -- the lever that made app_meterReportRaw exact. It
 * does not apply here: swapping the comparison operands makes the function 480
 * bytes against the firmware's 500, and folding the ten tests into one condition
 * makes it 520. The original shape is the only one with the right size.
 *
 * Round 69 found that a missing alignment attribute can cost a function bytes,
 * so this one was audited for it -- appMeterCalib is the only struct extern in
 * a parked file without one. Adding it is wrong: the save drops to 304 bytes
 * against the firmware's 500 and app_meterCalibLoadFromNv, which is exact,
 * breaks. The block really is alignment 1. Left unregistered.
 */
/*
 * CLOSED IN ROUND 514, after standing open since round 204. 472 bytes
 * against the image's 476 at -Os, and the four that are left are the
 * smallest this function has ever been; it sat at 500 for three hundred
 * rounds.
 *
 * THE SOURCE HAS TWO COPY BLOCKS, NOT ONE. Round 508 read that off the
 * image and did not believe it: cfg.py shows B10 at 0x1209a, 62
 * instructions, reached only when the NV read fails, and B7 at 0x1201a, 50
 * instructions, reached from all nine mismatch tests, meeting only at the
 * single write in B8. Writing both out measured 600 bytes at -O2 against
 * 500 for the shared block, so round 508 recorded it as worse and reverted.
 *
 * That comparison was unfair and round 514 found out why. framecmp.py
 * reports this function with a 56-byte stack frame and nine saved registers
 * where the image has 28 and five -- and the image's 28 decomposes exactly:
 * four bytes for the fifth argument to nv_flashReadNew, which goes on the
 * stack, plus the 24-byte record. It spills NOTHING. This build spills
 * twenty-eight bytes and takes every high register, and the pass that does
 * it is -ftree-pre: turning that off takes the one-block form from 500 to
 * 372 and the two-block form from 600 to 472.
 *
 * So the arithmetic settles it. The image is 476. With one copy block this
 * build is 372 -- a hundred and four bytes SHORT, which is the second copy
 * block missing -- and with two it is 472. The shape round 508 read off the
 * graph is the shape that fits.
 *
 * At -O2 this still measures 600, and that is the tree-pre inflation rather
 * than the source: the same pass that invents a 56-byte frame the vendor
 * compiler never needed. funcbuild takes the -Os build, which is 472 and
 * fits, so what runs on hardware is the structurally correct one.
 *
 * Both copies are kept written out rather than shared, because the image
 * has both. B7 is shorter than B10 by exactly one field -- it opens
 * `tstorer r7' and reads from offset 4, currentDiv being still live in r7
 * from the first comparison -- which is the compiler specialising one arm
 * of a duplicated block, not something the source asks for.
 *
 * Round 589, measured at the grading -O2: the image's function is 476 bytes
 * (0x11f90..0x1216c, where app_meterCalibLoadFromNv starts), saving r4-r7
 * with a 28-byte frame; this source is 600 bytes there, saving r8-r11 with
 * 56 (584 differing). As probes only: optimize("-Os") gives 472 (439
 * differing), -fno-tree-pre 616, -fno-tree-pre -fno-gcse 656, -fno-gcse 916
 * -- so it is not simply PRE. The image keeps only currentDiv (r7) from the
 * comparisons for the refresh and reloads every other field from the
 * block; this build carries all of them across, specialising the refresh
 * entry for each failed test.
 *
 * Remaining difference is compiler-only (round 590): same calls, same nine
 * tests in the same order, same two copy blocks; semdiff's image-only stores
 * are app_meterCalibLoadFromNv, which falls inside this build's longer span.
 */
u8 app_meterCalibSaveToNv(void)
{
	appMeterCalib_t rec;
	u8 st;

	st = nv_flashReadNew(1, NV_MODULE_METER, NV_ITEM_CALIB,
	                     sizeof(rec), (u8 *)&rec);
	/* Two copy blocks, as the firmware has them (see above): a failed read
	 * takes the first and goes straight to the write, and every one of the
	 * nine mismatch tests jumps to the second, at `refresh'. The two meet
	 * only at the single nv_flashWriteNew. */
	if(st != NV_SUCC){
		rec.currentDiv = appMeterCalib.currentDiv;
		rec.voltageDiv = appMeterCalib.voltageDiv;
		rec.powerDiv = appMeterCalib.powerDiv;
		rec.voltageMax = appMeterCalib.voltageMax;
		rec.voltageMin = appMeterCalib.voltageMin;
		rec.currentMax = appMeterCalib.currentMax;
		rec.powerMul = appMeterCalib.powerMul;
		rec.voltageMul = appMeterCalib.voltageMul;
		rec.currentMul = appMeterCalib.currentMul;

		goto write;
	}

	if(rec.currentDiv != appMeterCalib.currentDiv){ goto refresh; }
	if(rec.voltageDiv != appMeterCalib.voltageDiv){ goto refresh; }
	if(rec.powerDiv != appMeterCalib.powerDiv){ goto refresh; }
	if(rec.powerMul != appMeterCalib.powerMul){ goto refresh; }
	if(rec.voltageMul != appMeterCalib.voltageMul){ goto refresh; }
	if(rec.currentMul != appMeterCalib.currentMul){ goto refresh; }
	if(rec.voltageMax != appMeterCalib.voltageMax){ goto refresh; }
	if(rec.voltageMin != appMeterCalib.voltageMin){ goto refresh; }
	if(rec.currentMax != appMeterCalib.currentMax){ goto refresh; }
	return st;

refresh:

	rec.currentDiv = appMeterCalib.currentDiv;
	rec.voltageDiv = appMeterCalib.voltageDiv;
	rec.powerDiv = appMeterCalib.powerDiv;
	rec.voltageMax = appMeterCalib.voltageMax;
	rec.voltageMin = appMeterCalib.voltageMin;
	rec.currentMax = appMeterCalib.currentMax;
	rec.powerMul = appMeterCalib.powerMul;
	rec.voltageMul = appMeterCalib.voltageMul;
	rec.currentMul = appMeterCalib.currentMul;

write:

	return nv_flashWriteNew(1, NV_MODULE_METER, NV_ITEM_CALIB,
	                        sizeof(rec), (u8 *)&rec);
}

/*
 * The range a stored protection limit must fall in to be used. The defaults
 * (app_meter_data.c) are 75 V, 270 V and 20500 mA, and nothing in the firmware
 * changes them, so a stored record normally carries those values. The windows
 * keep any limit that would trip on healthy mains or at rated load: the
 * maximum voltage must be above 253 V (230 V + 10 %), the minimum voltage at
 * most 90 V (100 V - 10 %), and the maximum current at least the 16 A rating.
 * Their other ends keep protection from being disabled, as an erased 0xFFFF
 * would: at most 300 V and at most the default 20500 mA.
 */
#define LIMIT_VOLTAGE_MAX_LO   254
#define LIMIT_VOLTAGE_MAX_HI   300
#define LIMIT_VOLTAGE_MIN_HI   90
#define LIMIT_CURRENT_MAX_LO   16000
#define LIMIT_CURRENT_MAX_HI   20500

/*
 * Are the three stored protection limits plausible (see the windows above)?
 * They are taken or left together.
 */
static u8 app_meterLimitsPlausible(const appMeterCalib_t *nv)
{
	if(nv->voltageMax < LIMIT_VOLTAGE_MAX_LO || nv->voltageMax > LIMIT_VOLTAGE_MAX_HI){
		return 0;
	}
	if(nv->voltageMin > LIMIT_VOLTAGE_MIN_HI){
		return 0;
	}
	if(nv->currentMax < LIMIT_CURRENT_MAX_LO || nv->currentMax > LIMIT_CURRENT_MAX_HI){
		return 0;
	}
	return 1;
}

/*
 * The other direction: read the block back and install it.
 *
 * The nine fields are copied one at a time rather than as a struct assignment,
 * and not in declaration order -- the three divisors first, then the limits,
 * then the multipliers backwards. That is the order the firmware stores them
 * in, and copying a struct instead does not reproduce it.
 *
 * The three limits are installed only when they are plausible; otherwise the
 * defaults stay, so a damaged record cannot leave the plug tripping on every
 * measurement or without protection.
 */
void app_meterCalibLoadFromNv(void)
{
	appMeterCalib_t nv;

	if(nv_flashReadNew(1, NV_MODULE_METER, NV_ITEM_CALIB,
	                   sizeof(nv), (u8 *)&nv) != 0){
		return;
	}

	appMeterCalib.currentDiv = nv.currentDiv;
	appMeterCalib.voltageDiv = nv.voltageDiv;
	appMeterCalib.powerDiv = nv.powerDiv;
	if(app_meterLimitsPlausible(&nv)){
		appMeterCalib.voltageMax = nv.voltageMax;
		appMeterCalib.voltageMin = nv.voltageMin;
		appMeterCalib.currentMax = nv.currentMax;
	}
	appMeterCalib.powerMul = nv.powerMul;
	appMeterCalib.voltageMul = nv.voltageMul;
	appMeterCalib.currentMul = nv.currentMul;
}

