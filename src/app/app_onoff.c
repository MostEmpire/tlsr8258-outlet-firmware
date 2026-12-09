/*
 * app_onoff.c -- the application's On/Off cluster callback.
 *
 * Registered for cluster 0x0006 by zclClusterList at 0x2d2b8, which is how the
 * function was found at all: the table names it, and nothing else in the carved
 * application block did.
 *
 * The command set it answers is ordinary ZCL. What is worth reading is the
 * OnWithTimedOff arm, because it says how the plug stores the timing: the two
 * u16 from the payload go straight into the cluster's own OnTime (0x4001) and
 * OffWaitTime (0x4002) attributes, and a scaled copy of each drives a 100 ms
 * timer. The scale is x10, emitted as ((x << 2) + x) << 1 at 0x1315c -- so the
 * attributes are in tenths of a second, as the specification requires, and the
 * counters are in hundredths.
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
#include "sdk_ev_timer.h"
#include "app_onoff.h"
#include "app_output.h"
#include "app_persistence.h"
#include "app_schedule.h"
#include "app_attributes.h"
#include "zcl_reporting.h"

/* zcl_onoff.h */
#define ZCL_CMD_ONOFF_OFF           0x00
#define ZCL_CMD_ONOFF_ON            0x01
#define ZCL_CMD_ONOFF_TOGGLE        0x02
#define ZCL_CMD_OFF_WITH_EFFECT     0x40
#define ZCL_CMD_ON_WITH_TIMED_OFF   0x42

/* zcl_onoff.h: the OnWithTimedOff payload. onOffCtrl is not used here. */
typedef struct {
	u8  onOffCtrl;
	u16 onTime;
	u16 offWaitTime;
} zcl_onoff_onWithTimeOffCmd_t;

/*
 * The On/Off cluster's attribute storage, as this firmware lays it out. It is
 * not the SDK's zcl_onoff_attr_t: that orders the members onTime, offWaitTime,
 * onOff, globalSceneControl, startUpOnOff, whereas the attribute table puts
 * startUpOnOff at +4 and onOff at +8, with three manufacturer attributes
 * between them. The shared layout is read from the table at 0x2d388, and it is
 * corroborated by appAttrsSaveToNv, which persists exactly +4, +6, +7 and +8 --
 * the power-on behaviour, two manufacturer settings and the on/off state.
 *
 * That it is one object rather than several is not a guess either: the firmware
 * keeps a single base pointer and writes [r1,#0] and [r1,#2] from it.
 */

extern appOnOffAttrs_t appOnOffAttrs __attribute__((aligned(4)));
extern u16 appOnOffOnTimeTicks     __attribute__((aligned(4)));
extern u16 appOnOffOffWaitTicks    __attribute__((aligned(4)));
extern void *appOnOffTimedOffTimer __attribute__((aligned(4)));

static s32 app_onOffTimedOffTimerCb(void *arg);

/*
 * SETTLED, round 207. 152 bytes against the image's 152, 72 instructions
 * against 72, and 35 bytes differing -- all of it instruction selection.
 *
 * The two 0xFFFF tests are the interesting part. The image compares each value
 * against a pool word holding 0xFFFF; this build materialises **-0xFFFF** in
 * the same pool slot and tests `value + (-0xFFFF) == 0'. Identical condition,
 * one register fewer live, and no way to express the preference in C.
 *
 * The zero test goes the other way. The source says `onTime == 0 && offWait ==
 * 0', which the image compiles to two compares and two branches; this build
 * ORs the pair and tests once. Ours is the shorter of the two, which is why the
 * instruction counts come out equal despite neither block matching.
 *
 * Nothing here is a behavioural difference, and round 207 confirmed that the
 * hard way: this function is one of the nineteen substituted into
 * image_functional.bin, and the outlet ran on it.
 */
/*
 * Round 281: BYTE-EXACT, and what closed it was the shape of two conditions.
 *
 * The four guards on ON_WITH_TIMED_OFF were written the way anyone would write
 * them, as one `||' and one `&&'. GCC does two things to that pair. It combines
 * `onTime == 0 && offWait == 0' into `(onTime | offWait) == 0' -- an `tors'
 * where the firmware keeps two compares and a branch between them -- and it
 * rewrites `x == 0xFFFF' into `x + (-0xFFFF) == 0', an `tadds' plus a compare
 * against zero where the firmware compares against a register holding 0xFFFF.
 * The two changes cancel in size, so the function was 152 bytes against 152
 * with 35 differing, and looked like allocation noise.
 *
 * Splitting the `||' into two statements alone makes it worse (148 bytes, 52
 * differing). Nesting the `&&' alone makes it worse (156, 85). Doing **both**
 * is exact. The transforms interact: with only one of them separated GCC
 * re-combines across the boundary and lands in a third form. Worth keeping as a
 * method -- when a comparison chain is close but the instruction kinds are
 * wrong, separating one operator is not a test of the idea, because the passes
 * feed each other. Separate all of them, then put back whichever can be put
 * back.
 *
 * -fno-if-conversion, -fno-if-conversion2, -fno-thread-jumps and
 * -fno-tree-forwprop are all inert here, and this compiler does not accept
 * --param=logical-op-non-short-circuit or -fno-tree-ifcombine, so the source
 * was the only handle.
 */
u8 app_onOffCb(void *pAddrInfo, u8 cmdId, void *cmdPayload)
{
	switch(cmdId){
		case ZCL_CMD_ONOFF_OFF:
		case ZCL_CMD_ONOFF_ON:
		case ZCL_CMD_ONOFF_TOGGLE:
			/* The command id is the argument: 0 off, 1 on, 2 toggle. */
			app_onOffSet(cmdId);
			break;

		case ZCL_CMD_OFF_WITH_EFFECT:
			/* The effect and its variant are ignored; it is just an off. */
			app_onOffSet(0);
			break;

		case ZCL_CMD_ON_WITH_TIMED_OFF:{
			/* Read through the command's own struct, not as p[1]|(p[2]<<8).
			 * Under -fpack-struct an unaligned u16 member is fetched byte-wise
			 * in field order -- low byte first -- which is what the firmware
			 * does; the index form fetches the high byte first. */
			zcl_onoff_onWithTimeOffCmd_t *cmd =
			    (zcl_onoff_onWithTimeOffCmd_t *)cmdPayload;
			u16 onTime  = cmd->onTime;
			u16 offWait = cmd->offWaitTime;

			appOnOffAttrs.onTime = onTime;
			appOnOffOnTimeTicks = onTime * 10;
			appOnOffAttrs.offWaitTime = offWait;
			appOnOffOffWaitTicks = offWait * 10;

			/* 0xFFFF means "leave as is" in the specification, and a pair of
			 * zeroes has nothing to count, so neither starts the timer.
			 *
			 * Four tests, written as four statements rather than as an `||'
			 * pair and an `&&' pair, and that is what makes this function
			 * byte-exact -- see the note above the function. */
			if(onTime == 0xFFFF){
				break;
			}
			if(offWait == 0xFFFF){
				break;
			}
			if(onTime == 0){
				if(offWait == 0){
					break;
				}
			}

			if(appOnOffTimedOffTimer){
				ev_timer_taskCancel(&appOnOffTimedOffTimer);
			}
			appOnOffTimedOffTimer = ev_timer_taskPost(app_onOffTimedOffTimerCb,
			                                          0, 100);
			break;
		}

		default:
			break;
	}

	return 0;
}

/*
 * The actuator behind every On/Off command.
 *
 * Off and On set the state outright; Toggle reads the current one and inverts
 * it. Anything that ends up on also raises globalSceneControl, which is what
 * the specification asks for after an explicit On.
 *
 * All three paths then clear the timed-off state -- both attributes and both
 * tick counters -- before driving the output, so a plain On or Off cancels a
 * running OnWithTimedOff rather than leaving it to fire later.
 *
 * Only a change of state is reported and saved: the attribute report and the
 * deferred NV save are requested when the new state differs from the old one.
 */
/* This was long stuck at 88 bytes differing and nothing about its own source
 * fixed it. What fixed it was reconstructing the two functions that follow it
 * in the same translation unit: with them present the file lays out as the
 * firmware does and this function matches unchanged. Worth remembering -- a
 * function that will not converge may be waiting on its neighbours. */
void app_onOffSet(u8 cmd)
{
	/* Read before the dispatch, not inside the Toggle arm: the firmware loads
	 * it at 0x130a8, unconditionally, ahead of every comparison. */
	u8 cur = appOnOffAttrs.onOff;
	u8 on;

	if(cmd == ZCL_CMD_ONOFF_ON){
		appOnOffAttrs.globalSceneControl = cmd;
		on = 1;
	}else if(cmd == ZCL_CMD_ONOFF_OFF){
		on = 0;
	}else if(cur){
		on = 0;
	}else{
		appOnOffAttrs.globalSceneControl = 1;
		on = 1;
	}

	appOnOffAttrs.offWaitTime = 0;
	appOnOffAttrs.onTime = 0;
	appOnOffOffWaitTicks = 0;
	appOnOffOnTimeTicks = 0;

	appOnOffAttrs.onOff = on;

	/* A command that leaves the state as it was (a repeated On, a retry, or
	 * the start-up call re-applying the stored state) still drives the relay
	 * pin, but neither reports nor asks for the state to be saved. */
	if(on != cur){
		zcl_reportAttrChanged(1, 0x0006, 0x0000);
		appAttrsSaveRequest();
	}

	app_relaySet(on);
	app_indicatorUpdate();
	app_onOffTimerUpdate(on);
}

/*
 * Re-applies the stored output state at start-up, then mirrors StartUpOnOff
 * into the manufacturer attribute that reports the same thing.
 *
 * The mapping is where attribute 0x8002's meaning comes from: ZCL defines
 * StartUpOnOff 0xFF as "previous state", and this turns that into a 2. Tuya's
 * power-on-behaviour encoding is 0 off, 1 on, 2 previous, so the two are the
 * same setting in two encodings and 0xFF is the only value needing translation.
 */
void app_onOffApplyStartUp(void)
{
	u8 behaviour;

	app_onOffSet(appOnOffAttrs.onOff);

	behaviour = appOnOffAttrs.startUpOnOff;
	appOnOffAttrs.powerOnBehavior = (behaviour == 0xFF) ? 2 : behaviour;
}

/*
 * Called once one of the three manufacturer attributes has been written.
 *
 * 0x8002 is the power-on behaviour in Tuya's encoding, and this is where it is
 * mirrored onto the standard StartUpOnOff attribute: 0 and 1 pass through, and
 * 2 -- "previous state" -- becomes the 0xFF that ZCL uses for the same thing.
 * app_onOffApplyStartUp performs the reverse mapping at boot.
 *
 * 0x8001 is the indicator mode, so the indicator is refreshed immediately.
 * 0x8000 is the lock, which needs nothing beyond being stored.
 *
 * Every case, including an attribute this does not recognise, ends by asking
 * for the attribute set to be written back.
 */
void app_onOffMfgAttrWritten(u16 attrId, u8 value)
{
	if(attrId == 0x8002){
		appOnOffAttrs.startUpOnOff = value;
		if(value == 2){
			appOnOffAttrs.startUpOnOff = 0xFF;
		}
	}else if(attrId == 0x8001){
		appOnOffAttrs.indicatorMode = value;
		app_indicatorUpdate();
	}else if(attrId == 0x8000){
		appOnOffAttrs.childLock = value;
	}

	appAttrsSaveRequest();
}

/*
 * The button's toggle. It picks the new state itself rather than issuing the
 * ZCL Toggle command, and does nothing at all while the lock attribute is set.
 */
void app_onOffToggle(void)
{
	if(appOnOffAttrs.childLock != 0){
		return;
	}

	if(appOnOffAttrs.onOff != 0){
		app_onOffSet(0);
	}else{
		app_onOffSet(1);
	}
}

/*
 * The 100 ms tick behind OnWithTimedOff.
 *
 * Which counter runs depends on the current state: while on it counts OnTime
 * down and switches off when it reaches zero, while off it counts OffWaitTime
 * down and switches on. Either expiry returns -1, which stops the timer.
 *
 * When neither counter is running any more the timer handle is cleared as well
 * as stopped -- app_onOffCb tests that handle before posting a new timer, so
 * leaving it set would leak the cancel path.
 *
 * Round 281: BYTE-EXACT. The parked note below was right about the mechanism
 * and wrong about it being unreachable, so it is replaced rather than kept.
 *
 * What differed was one cross-jump. This build merged the two
 * `app_onOffSet(k); return -1' tails into a single call site with the argument
 * set by each predecessor; the firmware keeps them separate. -fno-crossjumping
 * reproduces the firmware here -- 5 bytes left of 128 -- but takes app_onOffSet
 * in this same file from exact to 69 differing, so the two functions want
 * opposite settings and the difference is a vendor heuristic, not a flag.
 * --param=max-crossjump-edges=1 and =2 behave identically to -fno-crossjumping.
 *
 * The source handle turned out to be the `else'. Written as
 *
 *     if(onOff == 1){ ... }else if(onOff == 0){ ... }
 *
 * the two arms are alternatives of one statement and GCC merges their tails.
 * Written as two separate `if' statements it does not, and the function is
 * exact. The two forms are equivalent here because onOff cannot be both values
 * and the first arm either returns or leaves onOff untouched.
 *
 * That is the same lesson as app_onOffCb above, one level up: separating an
 * `||' and an `&&' fixed the comparison chain there, and separating an `else'
 * fixes the block structure here. **When the difference is which blocks GCC
 * shares, the operator that joins them is the thing to take apart.** Four
 * spellings of the final "neither counter left" test -- nested, inverted, and
 * as an `||' -- change nothing, which is consistent: that test was never the
 * one being merged.
  */
static __attribute__((used)) s32 app_onOffTimedOffTimerCb(void *arg)
{
	if(appOnOffAttrs.onOff == 1){
		if(appOnOffOnTimeTicks != 0){
			appOnOffOnTimeTicks--;
			if(appOnOffOnTimeTicks == 0){
				app_onOffSet(0);
				return -1;
			}
		}
	}

	/*
	 * A second `if', not an `else if'. The two are equivalent -- onOff cannot
	 * be both, and the arm above either returns or leaves it alone -- but the
	 * else-if form lets GCC cross-jump the two `app_onOffSet(k); return -1'
	 * tails into one call site with the argument set by each predecessor,
	 * which the firmware does not do. See the note above the function.
	 */
	if(appOnOffAttrs.onOff == 0){
		if(appOnOffOffWaitTicks != 0){
			appOnOffOffWaitTicks--;
			if(appOnOffOffWaitTicks == 0){
				app_onOffSet(1);
				return -1;
			}
		}
	}

	if(appOnOffOnTimeTicks == 0 && appOnOffOffWaitTicks == 0){
		appOnOffTimedOffTimer = 0;
		return -1;
	}
	return 0;
}
