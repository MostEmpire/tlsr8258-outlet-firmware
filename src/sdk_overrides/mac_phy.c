/*
 * mac_phy.c -- the 802.15.4 radio PHY: bring-up, transceiver state, the
 * external PA, transmit, clear-channel assessment, and the two RF interrupt
 * handlers.
 *
 * ONE UNIT, AS THE VENDOR BUILT IT (round 588). The vendor's mac_phy.o was
 * compiled from a single source of the SDK's zigbee/mac/mac_phy.c lineage, and
 * this file is that unit's reconstructed half. Until round 588 the same
 * functions were spread over eight files (rf_cca.c, rf_irq.c, rf_cb.c,
 * rf_pa.c, rf_tx.c, rf_data.c, mac_phy_ed.c, mac_phy_init.c); the other half --
 * rf_reset, rf_edDetect, rf_TrxStateGet, rf_setChannel, rf_getChannel,
 * rf_setTxPower, rf_getLqi, rf_stopED, rf802154_tx_ready -- is unchanged from
 * the SDK and is still compiled from the mirrored zigbee/mac/mac_phy.c itself.
 *
 * Why it has to be one unit: the SDK's mac_phy.c (lines 452 and 606) gives
 * rf_rx_irq_handler and rf_tx_irq_handler
 *
 *     _attribute_ram_code_ __attribute__((optimize("-Os")))
 *
 * and the `optimize("-Os")' below is that, the vendor's own source attribute,
 * not a code-generation lever chosen here. In GCC 4.5 the attribute does more
 * than its own function: parsing it applies -Os's `--param
 * min-crossjump-insns=1', and nothing puts the parameter back, so it is in
 * force for the whole translation unit. Split across files, the functions that
 * do not carry the attribute never saw it, and that is what rf_performCCA,
 * rfInitTimerCb and rf_tx_irq_handler were parked on.
 *
 * Measured with the twelve functions in one trial file (round 588): with the
 * attribute, rf_performCCA, rf_tx_irq_handler and every function that was
 * already exact are byte-exact, rfInitTimerCb is 8 differing (was 184),
 * rf_rx_irq_handler 757 (was 781); without it, the old numbers return
 * exactly (76, 40, 184, 781). Five function orders were graded -- the SDK's,
 * the image's, the SDK's reversed, the handlers first, the handlers last --
 * and all five give identical results, so the leak is not "onto the functions
 * after the attribute": it covers the unit, which is what GCC compiling the
 * whole unit after parsing it would do. The order below is therefore the SDK
 * source's, with this build's additions (the callback setters,
 * rfInitTimerCb) next to what they belong with.
 *
 * Placement: the vendor's _attribute_ram_code_ puts rf_performCCA, the two
 * setters, rf_paShutDown, rf_setTrxState, rf802154_tx and both handlers in
 * .ram_code (0x250..0x7d0 in the image). Here they keep per-function .text
 * sections and the link places them, as before; a section never changes the
 * instructions.
 *
 * Image layout of the vendor object: .ram_code 0x250 rf_performCCA, 0x2c8
 * rf_setRxDoneCb, 0x2d4 rf_setTxDoneCb, 0x2e0 rf_paShutDown, 0x30c
 * rf_setTrxState, 0x3d0 rf802154_tx, 0x414 rf_rx_irq_handler, 0x760
 * rf_tx_irq_handler; .text 0xcdbc rf_edDetect, 0xce00 rfInitTimerCb, 0xcef4
 * rf_TrxStateGet ... 0xcfec rf802154_tx_ready, 0xd014 rf_startED, 0xd040
 * rf_reset, 0xd0f8 rf_init.
 */

/*
 * Copyright (c) 2021, Telink Semiconductor (Shanghai) Co., Ltd. ("TELINK")
 *   (the Telink Zigbee SDK, whose functions this file replaces)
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
 * The parts taken from the Telink Zigbee SDK are also available under the
 * Apache License, Version 2.0 (external/SDK/LICENSE.txt).
 *
 * SPDX-License-Identifier: LGPL-3.0-or-later
 */
#include "fw.h"
#include "rf_phy.h"
#include "rf_phy_api.h"
#include "rf_callbacks.h"
#include "rf_cca.h"
#include "sdk_drv_gpio.h"
#include "sdk_drv_hw.h"
#include "sdk_ev_poll.h"
#include "sdk_mac_phy.h"
#include "sdk_register.h"
#include "sdk_string.h"
#include "sdk_zb_config.h"
#include "sdk_zb_mac.h"
#include "sys_diags.h"
#include "mac_frame.h"
#include "mac_common.h"
#include "mac_indirect_data.h"
#include "mac_trx.h"
#include "zb_buffer_model.h"
#include "radio_drv.h"
#include "app_timers.h"
#include "drv_callbacks.h"  /* irq_callback, timerCb_t, ev_poll_callback_t */

/*
 * Alignment views. Both objects are word-aligned, and this unit's code relies
 * on it: the PA paths load the channel out of g_zbInfo with the base known to
 * be 4-aligned, and rf_mac_ack_build clears rf_ack_buf three words at a time
 * rather than twelve bytes one at a time. rf_ack_buf is defined
 * _attribute_aligned_(4) in the SDK's mac_phy.c, so in the vendor's unit every
 * function saw it aligned; one view for the whole file is the faithful form
 * (rf_rx_irq_handler, its other reader, compiles the same either way).
 */
extern zb_info_t g_zbInfo __attribute__((aligned(4)));	/* alignment view: this unit sees it 4-aligned */
extern u8 rf_ack_buf[12] __attribute__((aligned(4)));	/* alignment view: this unit sees it 4-aligned */

/*
 * g_sysDiags (sdk_zb_config.h) gets deliberately *no* aligned view here. The
 * object does sit on a word boundary, but -fpack-struct gives the type
 * alignment 1 and the firmware reads the u32 at +4 and the u16 at +74 one byte
 * at a time -- which it would only do if the
 * compiler had no alignment to exploit. Adding the attribute turns both into
 * single word and halfword accesses and the function stops matching.
 */


/* ---- this unit's data -------------------------------------------------- */

/*
 * The two completion hooks and the CCA state; the rest of the SDK file's data
 * (rf_rxBuf, rfMode, rf_busyFlag, rf_tx_buf, rf_ack_buf, the ED counters) is
 * defined by the mirrored zigbee/mac/mac_phy.c and declared in sdk_mac_phy.h.
 */
rf_rxDoneCb_t rf_rxDoneCb;
rf_txDoneCb_t rf_txDoneCb;
ccaState_t ccaThreshold __attribute__((aligned(4)));


/* ---- bring-up ---------------------------------------------------------- */

/* zigbee/mac/includes/mac_phy.h */
#define CCA_THRESHOLD       (-70)

/* proj/drivers/drv_radio.h: ZB_RADIO_DMA_HDR_BUILD(pBuf, len) */
#define ZB_RADIO_DMA_HDR_BUILD(pBuf, len)	do{	\
						u8 *p = pBuf;	\
						p[0] = len + 1;	\
						p[1] = 0;	\
						p[2] = 0;	\
						p[3] = 0;	\
					}while(0)

/*
 * Pre-build the immediate acknowledgement frame in rf_ack_buf: the DMA
 * header for a 3-byte MAC frame, PHY length 5 (with the FCS), and frame
 * control 0x0002. rf_rx_irq_handler fills in the sequence number at +7 and
 * the frame-pending bit for each frame it acknowledges.
 */
static void rf_mac_ack_build(void)
{
	/* ack buf */
	memset(rf_ack_buf, 0, 12);

	ZB_RADIO_DMA_HDR_BUILD(rf_ack_buf, 3);

	rf_ack_buf[4] = 5;
	rf_ack_buf[5] = 0x02;
	rf_ack_buf[6] = 0x00;
}

/*
 * rf_init is the SDK's zigbee/mac/mac_phy.c rf_init(), plus two statements
 * this build appended:
 *
 *   1. CCA_THRESHOLD stopped being a macro. In the SDK, rf_performCCA compares
 *      the averaged RSSI against the constant -70; here it compares against a
 *      variable at 0x8422b0, which rf_init seeds with that same -70. Both
 *      rf_performCCA and rf_edDetect read it, so it is a threshold someone
 *      wanted to be able to change at runtime.
 *
 *   2. A software timer at 0x843600 is armed for 5000 milliseconds. Dispatch
 *      entry 32 pairs it with rfInitTimerCb at 0xce00, which adapts the clear
 *      channel assessment threshold from the recorded samples.
 *
 * Names: ccaThreshold is the SDK's own macro name; swTimerStart and
 * rfInitTimer are ours, from what the code does. Everything else is the SDK's.
 */
void rf_init(void)
{
	rf_reset();

	rf_mac_ack_build();

	/* Register ED-Scan polling function, but disable it at beginning. */
	ev_on_poll(EV_POLL_ED_DETECT, rf_edDetect);
	ev_disable_poll(EV_POLL_ED_DETECT);

	ccaThreshold.threshold = CCA_THRESHOLD;
	swTimerStart(&rfInitTimer, 5000);
}


/* ---- transceiver state and the external PA ---------------------------- */

/*
 * Telink's RF driver can drive an outboard PA through two GPIOs, one for
 * transmit and one for receive. Whether a board has one is a run-time fact, not
 * a build-time one: fPaEn is set when the pins are configured, and every
 * function that touches the PA checks it first. This outlet does not appear to
 * populate a PA -- nothing in the image sets the pins -- but the driver code is
 * linked in regardless, so it has to be reconstructed to account for the bytes.
 *
 * The pins are u32 rather than u16: the firmware loads them with a word load,
 * which is also why they are word-aligned in .data.
 */

/*
 * Put the transceiver into a state, taking the external PA with it.
 *
 * The PA lines are driven before the radio changes state, so the amplifier is
 * already pointing the right way when the transceiver starts. Transmit then
 * waits 120 us: the PA needs that long to settle, and keying it into a
 * transmission that has already begun would clip the start of the frame.
 *
 * The channel is re-read from the MAC PIB on every path rather than once at the
 * top, so a channel change that lands between two calls takes effect on the
 * next one without this function having to be told about it.
 *
 * rfMode records the state the radio was put into, not the one requested --
 * asking for AUTO leaves RX behind, because that is what was programmed.
 */
void rf_setTrxState(u8 state)
{
	u8 mode;

	if(state == RF_STATE_RX || state == RF_STATE_AUTO){
		if(fPaEn){
			drv_gpio_write(rf_pa_txen_pin, 0);
			drv_gpio_write(rf_pa_rxen_pin, 1);
		}
		rf_trx_state_set(RF_STATE_RX,
		                 RF_CHAN_TO_FREQ_OFFSET(g_zbInfo.macPib.phyChannelCur));
		mode = RF_MODE_RX;
	}else if(state == RF_STATE_TX){
		if(fPaEn){
			drv_gpio_write(rf_pa_txen_pin, 1);
			drv_gpio_write(rf_pa_rxen_pin, 0);
		}
		rf_trx_state_set(RF_STATE_TX,
		                 RF_CHAN_TO_FREQ_OFFSET(g_zbInfo.macPib.phyChannelCur));
		sleep_us(120);
		mode = RF_MODE_TX;
	}else{
		rf_paShutDown();
		rf_trx_state_set(RF_STATE_OFF,
		                 RF_CHAN_TO_FREQ_OFFSET(g_zbInfo.macPib.phyChannelCur));
		mode = RF_MODE_OFF;
	}

	rfMode = mode;
}


/* ---- energy detect ----------------------------------------------------- */

/*
 * Start an energy detect scan. This is the SDK's rf_startED() with one number
 * changed: the SDK primes the smoothed RSSI at -110 dBm, this build primes it
 * at -90. That is the only difference in the whole function, and it is a
 * deliberate one -- a higher floor makes the plug read a busier channel and
 * pick differently during a scan.
 *
 * Everything else, including the enum ordinals, is the SDK's:
 * EV_POLL_ED_DETECT is 0 in app_cfg.h, RF_STATE_ED is 2 in mac_phy.h.
 */
void rf_startED(void)
{
	soft_rssi = -90;
	sum_rssi = 0;
	cnt_rssi = 0;
	ev_enable_poll(EV_POLL_ED_DETECT);
	/* Change to ED mode */
	rf_setTrxState(RF_STATE_ED);
}


/* ---- clear-channel assessment ------------------------------------------ */

/*
 * Deciding whether the channel is clear before transmitting.
 *
 * The radio reports RSSI as an unsigned byte biased by 110, so the signed
 * dBm figure is `sample - 110'. This averages that reading over a fixed window
 * of system ticks rather than taking one sample, because a single reading
 * catches whatever happened to be on the air at that instant.
 *
 * The window is 2048 ticks, written by the firmware as 128 << 4. What a tick is
 * worth is not established here -- reg_system_tick's rate is set elsewhere --
 * so it is left as the number the firmware uses rather than converted into a
 * time that would only look authoritative.
 *
 * The answer is PHY_CCA_IDLE or PHY_CCA_BUSY, and it takes two things to be
 * idle: the measured average must be at or below the threshold, *and* the
 * radio's own busy flag must be clear. Either one alone says busy.
 *
 * BYTE-EXACT since round 588, with no change to the body: what it lacked was
 * the unit's leaked `--param min-crossjump-insns=1' (file header). The notes
 * below are the history of the 76 differing bytes it was parked on, and they
 * still describe what that parameter does: loop header copying copies the
 * test into a guard at the top, and the extra crossjumping folds it back into
 * the shared bottom test the firmware branches into.
 *
 * Round 279 compiled it with -fno-tree-ch and came out at the exact size with
 * twelve bytes differing, all one register swap -- the firmware keeps `start'
 * in r2 and the window in r4 -- plus two independent moves issued in the other
 * order. With loop header copying on, the 76 bytes after the guard shifted; no
 * source spelling bridged it (while, do-while, for, and an explicit elapsed
 * variable all gave 76 or worse).
 *
 * The explicit `elapsed' is what the -fno-tree-ch result identified: writing
 * the condition as a direct volatile read gives 116 bytes and 95 differing
 * there, four bytes short, because the subtraction then exists only once. The
 * firmware computes it twice, once before the loop and once at the foot of the
 * body, which is a variable being assigned in two places in the source.
 */

/* platform/chip_8258/register.h */
#define reg_rf_rssi       (*(volatile u8 *)0x800441)

/* The radio's RSSI byte is offset by this to give dBm. */
#define RSSI_BIAS         110

/* How long to average over, in system ticks. */
#define CCA_WINDOW_TICKS  (128 << 4)

/*
 * TX_BUSY (sdk_mac_phy.h) is bit 1 of rf_busyFlag. This file called it
 * RF_BUSY_RX until round 472, which was wrong by one bit in the direction that
 * matters: the vendor's enum (mac_trx_api.h:98) puts RX_BUSY at bit 0 and
 * TX_BUSY at bit 1, so the name said "receiving" about the bit that means
 * "transmitting". The value was always right and the behaviour never changed;
 * only the name lied. The test below reads correctly with it fixed -- the
 * channel is reported clear when this device is **not transmitting**.
 */


/*
 * Round 175 corrected the sample count from u32 to s32, and the correction is
 * invisible to every summary this project uses.
 *
 * The average is `sum / n' with sum signed. Declared u32, C's usual arithmetic
 * conversions make the whole division unsigned and the build calls __udivsi3 at
 * 0x140c; the firmware calls __divsi3 at 0x1404. Both are four-byte calls, so
 * the function is 120 bytes either way and exactly 76 bytes differ either way.
 * Size, difference count and instruction mix all agree, and the two programs
 * divide differently.
 *
 * It was found by reading which addresses the calls go to instead of how many
 * bytes disagree. Worth remembering: a wrong call target is a semantic error
 * that costs nothing measurable.
 */
u8 rf_performCCA(void)
{
	u32 start = reg_system_tick;
	s32 sum;
	s32 n;
	s8  avg;

	u32 elapsed;

	sum = (s8)(reg_rf_rssi - RSSI_BIAS);
	n = 1;
	elapsed = reg_system_tick - start;

	while(elapsed <= CCA_WINDOW_TICKS){
		sum += (s8)(reg_rf_rssi - RSSI_BIAS);
		n++;
		elapsed = reg_system_tick - start;
	}

	avg = sum / n;

	/*
	 * Eight assessments, kept for rfInitTimerCb below -- which is what reads
	 * them, and what this comment said nothing did. The reader had no name
	 * until round 211 and no body anyone had read until round 212, so "nothing
	 * reads it" was true of the symbol table rather than of the firmware.
	 */
	if(ccaThreshold.sampleCount <= CCA_SAMPLE_LOG - 1){
		ccaThreshold.samples[ccaThreshold.sampleCount] = avg;
		ccaThreshold.sampleCount++;
	}

	if(ccaThreshold.threshold < avg){
		return PHY_CCA_BUSY;
	}

	return ((rf_busyFlag & TX_BUSY) == 0) << 2;
}

#define RF_CCA_FLOOR_SPREAD_DB      14
#define RF_CCA_MARGIN_DB            5
#define RF_CCA_MIN_FLOOR_SAMPLES    5
#define RF_CCA_RAISE_ON_SPREAD_DB   2
#define RF_CCA_THRESHOLD_MAX        (-55)
#define RF_CCA_THRESHOLD_MIN        (-70)

/*
 * rfInitTimerCb -- the adaptive clear-channel-assessment threshold.
 *
 * Round 211 found this function unnamed, 244 bytes sitting between rf_edDetect
 * and rf_TrxStateGet with nothing calling it by name, and identified it from a
 * word in the .data load image holding its address next to `rfInitTimer'. Round
 * 212 read the body, and the global it works on settles what it is for: it is
 * already named `ccaThreshold'.
 *
 * The samples are energy readings in dBm and the arithmetic is a noise-floor
 * estimate:
 *
 *   * nothing happens until eight samples have been collected;
 *   * they are bubble-sorted ascending, with the bound shrinking to the last
 *     swap, so an already-quiet channel set costs one pass;
 *   * the run of samples within 14 dB of the quietest is taken as the floor and
 *     the rest discarded as interference;
 *   * their mean plus 5 dB becomes the candidate threshold.
 *
 * Two asymmetries are the interesting part.
 *
 * The threshold rises immediately to the candidate but falls only one dB per
 * call. A noisy environment has to be believed at once -- transmitting into
 * interference wastes the packet -- while a quiet one has to be believed slowly,
 * because a single quiet sample set is not evidence the neighbour's microwave
 * has been unplugged.
 *
 * And when fewer than five samples cluster near the floor, the estimate is
 * rejected outright and the threshold is simply raised 2 dB. A spread-out set
 * means the readings disagree, and the safe response to disagreement is to
 * become less willing to transmit rather than to average the noise.
 *
 * The result is clamped to -70..-55 dBm, so neither behaviour can run away.
 *
 * Returning zero keeps the timer running, where -1 would cancel it -- the same
 * convention as every other periodic callback in this firmware.
 *
 * NOT BYTE-EXACT: 248 bytes against 244, 8 differing (round 588, in this
 * unit; 256 bytes and 184 differing while it was compiled apart from the
 * handlers' -Os attribute). Three re-spellings read off the image: the sort
 * repeats `while(last)' -- the image tests the last swap against 0 and then
 * 1, which is the inner loop's `i < limit' guard threaded into a `last != 0'
 * test (a pass with limit 1 does nothing, so `while(last > 1)' was the same
 * sort); the swap stores samples[i] first; and the threshold update is one
 * store of a conditional value.
 *
 * What is left are the 8: the inner bound compared limit first (`cmp r12,
 * r3') where the image compares i first, and &samples[1] for the sum loop a
 * literal of its own where the image adds 3 to the table's base -- the 4
 * bytes of size. Measured under the unit's parameter (round 587), all 8 or
 * worse: 443 of the 720 orders of the six declarations, `limit > i' and
 * `floorCount > i', the table through a struct pointer, the sum loop through
 * `s8 *p' indexed (8) or walked (12). Before the parameter was known: the
 * outer loop as `do ... if(!last) break' or `for(;;)' or `while(last){ limit
 * = last; ... }', the compare written `limit > i', limit or i declared first,
 * the swap through two locals, all without effect.
 *
 * Round 589, the outer-loop forms re-measured under the unit's parameter:
 * `for(;;){ ... if(!last) break; limit = last; }', the same as a do/while(1),
 * and `while((limit = last))' are all 8; `while(last){ limit = last; ... }'
 * and `for(limit = 8; limit; limit = last)' are 10 -- the inner compare stays
 * `limit > i' and the sum loop's bound swaps to `i < floorCount' instead, so
 * both compares follow SSA version order; `while(last > 1)' is 240 bytes.
 *
 * Remaining difference is compiler-only (round 590): &samples[1] as base+3 vs a literal (same address) and the bound compare's operand order.
 */
s32 rfInitTimerCb(void *arg)
{
	u8  i;
	u8  limit;
	u8  last;
	u8  floorCount;
	s16 sum;
	s8  candidate;

	if(ccaThreshold.sampleCount < CCA_SAMPLE_LOG){
		return 0;
	}

	limit = CCA_SAMPLE_LOG;
	do{
		last = 0;
		for(i = 1; i < limit; i++){
			if(ccaThreshold.samples[i - 1] > ccaThreshold.samples[i]){
				s8 t = ccaThreshold.samples[i];

				ccaThreshold.samples[i] = ccaThreshold.samples[i - 1];
				ccaThreshold.samples[i - 1] = t;

				last = i;
			}
		}
		limit = last;
	}while(last);

	floorCount = CCA_SAMPLE_LOG;
	for(i = 0; i < CCA_SAMPLE_LOG; i++){
		if(ccaThreshold.samples[CCA_SAMPLE_LOG - 1 - i] - ccaThreshold.samples[0]
		   <= RF_CCA_FLOOR_SPREAD_DB){
			floorCount = CCA_SAMPLE_LOG - i;
			break;
		}
	}

	if(floorCount < RF_CCA_MIN_FLOOR_SAMPLES){
		ccaThreshold.threshold += RF_CCA_RAISE_ON_SPREAD_DB;
	}else{
		sum = 0;
		for(i = 0; i < floorCount; i++){
			sum += ccaThreshold.samples[i];
		}

		candidate = sum / floorCount + RF_CCA_MARGIN_DB;

		ccaThreshold.threshold = (ccaThreshold.threshold < candidate)
		                         ? candidate : ccaThreshold.threshold - 1;
	}

	if(ccaThreshold.threshold > RF_CCA_THRESHOLD_MAX){
		ccaThreshold.threshold = RF_CCA_THRESHOLD_MAX;
	}else if(ccaThreshold.threshold < RF_CCA_THRESHOLD_MIN){
		ccaThreshold.threshold = RF_CCA_THRESHOLD_MIN;
	}

	ccaThreshold.sampleCount = 0;

	return 0;
}


/* ---- the completion hooks ---------------------------------------------- */

/*
 * Installing the radio's two completion callbacks. 0x2c8 and 0x2d4, twelve
 * bytes each. A store and a return; there is no validation and no old value
 * returned, so installing a callback is final until something installs
 * another. Neither is in the SDK's mac_phy.c; both sit in this object's
 * .ram_code between rf_performCCA and rf_paShutDown.
 *
 * rf_rxDoneCb is the one rf_rx_irq_handler consults before doing anything else
 * with a received frame -- returning zero from it swallows the frame -- so this
 * is the hook a sniffer or a test harness would use to see traffic the MAC
 * would otherwise filter away.
 */
void rf_setRxDoneCb(rf_rxDoneCb_t cb)
{
	rf_rxDoneCb = cb;
}

/* The transmit hook: rf802154_tx asks it before each frame; see there. */
void rf_setTxDoneCb(rf_txDoneCb_t cb)
{
	rf_txDoneCb = cb;
}


/* ---- transmit ---------------------------------------------------------- */

/* The length byte sits at +4 and the PHY payload begins at +5. */
#define RF_TX_BUF_LEN_OFF   4
#define RF_TX_BUF_PAYLOAD   5

/*
 * Handing a prepared 802.15.4 frame to the radio.
 *
 * rf_tx_buf holds the frame the MAC has already built: a length byte at +4 and
 * the PHY payload from +5. Everything below +4 is the DMA header the radio
 * engine wants in front of it, which is why the transmit call is given the
 * buffer base while the callback is given the payload.
 *
 * The callback is a veto rather than a notification. If one is installed it is
 * asked first, with the payload and its length, and a zero answer abandons the
 * transmission; only a non-zero answer -- or no callback at all -- lets the
 * frame go out. That is what makes the test read `!cb || cb(...)'.
 *
 * reg_rf_irq_status's FLD_RF_IRQ_TX and FLD_RF_IRQ_RX are sdk_register.h's.
 * Writing bit 1 is rf_drv.h's rf_tx_finish_clear_flag, writing bit 0 is
 * rf_rx_finish_clear_flag; both are cleared here so a stale flag from the
 * previous frame cannot be mistaken for this one finishing.
 */
void rf802154_tx(void)
{
	if(!rf_txDoneCb ||
	   rf_txDoneCb(&rf_tx_buf[RF_TX_BUF_PAYLOAD],
	               rf_tx_buf[RF_TX_BUF_LEN_OFF])){
		rf_setTrxState(RF_STATE_TX);

		reg_rf_irq_status = FLD_RF_IRQ_TX;
		reg_rf_irq_status = FLD_RF_IRQ_RX;

		rf_tx_pkt(rf_tx_buf);
	}
}


/*
 * Drop both PA enables. Called on the paths that leave the radio idle, so that
 * a PA is not left keyed with no transmission behind it.
 */
void rf_paShutDown(void)
{
	if(fPaEn){
		drv_gpio_write(rf_pa_txen_pin, 0);
		drv_gpio_write(rf_pa_rxen_pin, 0);
	}
}


/* ---- the RF interrupt handlers ----------------------------------------- */

/*
 * platform/services/b85m/irq_handler.c calls both from the RF interrupt; the
 * SDK's mac_phy.c defines both (lines 452 and 606), with the
 * `optimize("-Os")' they carry here. Earlier rounds took them for closed
 * library code and recovered them from the image; the transmit handler is
 * the SDK's, the receive handler this build's own
 * variant of it (the receive-done veto hook, the hand-built acknowledgement
 * with its turnaround wait).
 *
 * The receive DMA channel. Acknowledged at the top of the receive interrupt and
 * re-armed on every path out of it, so the radio always leaves the handler able
 * to take the next frame.
 */
#define reg_dma_rx_rdy0     (*(volatile u8 *)0x800c20)
#define FLD_DMA_CHN_RF_RX   0x04

/* Where the receive DMA will put the next frame. Only the low sixteen bits are
 * programmable; every buffer lives in the same 64 KB of SRAM. */
#define reg_dma_rf_rx_addr  (*(volatile u16 *)0x800c08)

/*
 * Bit 13 lets the receiver restart itself. It is dropped around the hand-built
 * acknowledgement so the radio cannot fall back into receive between the
 * turnaround and the transmission, and restored once the frame is away.
 */
#define reg_rf_rx_auto      (*(volatile u32 *)0x800640)
#define FLD_RF_RX_AUTO      0x2000

/*
 * The receive buffer's shape, and the four bytes the radio appends after the
 * frame. In the status byte, bit 4 set with bits 0 and 6 clear is a CRC that
 * checked out; 0x51 is the mask of all three. The length byte at +4 counts the
 * MAC frame only, so a whole DMA buffer is nine bytes longer: four of DMA
 * length, one of length, and four of trailer.
 */
#define RF_ZIGBEE_PACKET_CRC_OK(p)        (((p)[(p)[0] + 3] & 0x51) == 0x10)
#define RF_ZIGBEE_PACKET_LENGTH_OK(p)     ((p)[0] == (p)[4] + 9)
#define RF_ZIGBEE_PACKET_TIMESTAMP_GET(p) ((p)[(p)[0] - 4]        | \
                                          ((p)[(p)[0] - 3] << 8)  | \
                                          ((p)[(p)[0] - 2] << 16) | \
                                          ((p)[(p)[0] - 1] << 24))
#define RF_ZIGBEE_PACKET_RSSI_GET(p)      ((s8)((p)[(p)[0] + 2] - 80))

/*
 * How long the acknowledgement waits before going out. 802.15.4 asks for twelve
 * symbol periods, which is 192 us; this driver allows 120 and measures it from
 * the moment the radio was told to turn round, so the wait below covers only
 * what is left after the pending-data lookup.
 */
#define MAC_ACK_TURNAROUND_US     120

/* Ticks to wait for the acknowledgement's transmit-done before giving up. */
#define RF_TX_DONE_TIMEOUT_TICKS  16000

/* rf_rxDoneCb (rf_callbacks.h) is installed by rf_setRxDoneCb. Returning zero
 * swallows the frame: the MAC never sees it and no acknowledgement is sent. */

/*
 * What the MAC filter reports back about a frame: two bytes written through
 * separate pointers, because the return value is already the source address.
 * The vendor's names, from the published mac_phy.c, are fDrop and fAck --
 * `zb_macDataFilter(macPld, len, &fDrop, &fAck)'. fAck says what kind of
 * frame arrived, not who it was addressed to (it was `dstMatch' until round
 * 472): set, and zb_macDataRecvHander treats the frame as an acknowledgement
 * that never reaches the stack.
 */


/*
 * The radio's receive interrupt: validate the frame, acknowledge it if it asked
 * to be, hand the buffer to the MAC and give the DMA a fresh one.
 *
 * The ordering is the interesting part, and the turnaround deadline dictates
 * it. Everything that can happen before the acknowledgement has to, because
 * once the deadline is close there is no time left: the radio is switched to
 * transmit *before* a receive buffer is even asked for, the pending-data lookup
 * runs while the turnaround is still counting down, and only then does the
 * handler wait out whatever remains of the 120 us.
 *
 * A frame is dropped silently, with no acknowledgement, at four points: a bad
 * CRC or length, a transmission already in progress, a receive-done callback
 * that returns zero, and the MAC filter deciding the frame is not ours. The
 * fifth failure -- no free buffer to swap in -- is treated differently. The
 * radio is turned back round and the loss is counted, because that frame was
 * addressed to this device and only resources stopped it.
 *
 * BYTE-EXACT (round 589), compiled -Os as the vendor's attribute says.
 * Round 588 left it at 832 bytes against 844, 757 differing; three SDK
 * spellings (zigbee/mac/mac_phy.c's own) closed it:
 *
 *   fAck and fDrop are two separate locals, fAck declared first, as the SDK
 *   has them (757 to 339). The firmware keeps them at sp+11 and sp+10. Until
 *   round 588 they were one two-byte struct, which at -O2 saved a register
 *   and the frame's spill; at -Os that is no longer true.
 *
 *   The source-address mode is the SDK's if/else-if from ZB_ADDR_NO_ADDR, and
 *   the pending-data test is `cmdDataReq && srcAddrMode' (to 122, and the
 *   image's 844 bytes); the data-request flag is the SDK's one boolean
 *   expression over a frameType local (122 to 0, with the wait loop below).
 *
 *   The transmit-done wait is the SDK's `while(!TX_DONE &&
 *   !clock_time_exceed(...));' with clock_time_exceed's comparison written
 *   out (it is an inline in the 8258 SDK's timer.h; 16000 ticks is its
 *   1000 us at 16 ticks/us). Written as a loop with a break inside, as
 *   before, it is 165 differing.
 *
 * Two corrections from earlier rounds are still load-bearing:
 *
 *   The diagnostics counters are read a byte at a time. `g_sysDiags' must
 *   therefore *not* carry an alignment attribute (see the note at the top).
 *
 *   The struct had to grow two bytes at +76. lastMessageLQI was already fixed
 *   at +78 by the transmit handler's increment at +81, so naming the u32 at +4
 *   and the u16 at +74 left a two-byte hole rather than closing one. The hole
 *   is real and still unidentified.
 *
 * (Rounds 151 to 153 quoted the differing count as a code size; tryfile prints
 * the count of bytes that *differ*, and the size is the `+N' beside it.)
 */
__attribute__((optimize("-Os")))
void rf_rx_irq_handler(void)
{
	u8 *p = rf_rxBuf;

	u8 fAck = 0;	/* the SDK's two filter outputs, in its order */
	u8 fDrop = 0;
	u8  payloadLen;
	u8 *payload;
	u8 *pSrcAddr;
	u8 *pNewBuf;
	u32 ackStart = 0;

	reg_dma_rx_rdy0 &= ~FLD_DMA_CHN_RF_RX;
	g_sysDiags.macRxIrqCnt++;

	if(!RF_ZIGBEE_PACKET_CRC_OK(p) || !RF_ZIGBEE_PACKET_LENGTH_OK(p) ||
	   (rf_busyFlag & TX_BUSY)){
		g_sysDiags.macRxCrcFail++;
		rf_rxBuf[0] = 0;
		rf_rxBuf[4] = 0;
		reg_dma_rx_rdy0 |= FLD_DMA_CHN_RF_RX;
		return;
	}

	payloadLen = p[4];
	payload    = p + 5;

	if(rf_rxDoneCb &&
	   rf_rxDoneCb(payload, payloadLen,
	               RF_ZIGBEE_PACKET_TIMESTAMP_GET(p),
	               RF_ZIGBEE_PACKET_RSSI_GET(p)) == 0){
		rf_rxBuf[0] = 0;
		rf_rxBuf[4] = 0;
		reg_dma_rx_rdy0 |= FLD_DMA_CHN_RF_RX;
		return;
	}

	pSrcAddr = zb_macDataFilter(payload, payloadLen, &fDrop, &fAck);
	if(fDrop){
		rf_rxBuf[0] = 0;
		rf_rxBuf[4] = 0;
		reg_dma_rx_rdy0 |= FLD_DMA_CHN_RF_RX;
		return;
	}

	if(payload[0] & MAC_FCF_ACK_REQ_BIT){
		if(fPaEn){
			drv_gpio_write(rf_pa_txen_pin, 1);
			drv_gpio_write(rf_pa_rxen_pin, 0);
		}
		rf_trx_state_set(RF_STATE_TX,
		                 RF_CHAN_TO_FREQ_OFFSET(g_zbInfo.macPib.phyChannelCur));
		ackStart = reg_system_tick;
	}

	pNewBuf = tl_getRxBuf();
	if(pNewBuf == 0){
		if(payload[0] & MAC_FCF_ACK_REQ_BIT){
			if(fPaEn){
				drv_gpio_write(rf_pa_txen_pin, 0);
				drv_gpio_write(rf_pa_rxen_pin, 1);
			}
			rf_trx_state_set(RF_STATE_RX,
			                 RF_CHAN_TO_FREQ_OFFSET(g_zbInfo.macPib.phyChannelCur));
		}
		g_sysDiags.phytoMACqueuelimitreached++;
		rf_rxBuf[0] = 0;
		rf_rxBuf[4] = 0;
		reg_dma_rx_rdy0 |= FLD_DMA_CHN_RF_RX;
		return;
	}

	rf_rxBuf = pNewBuf;
	pNewBuf[0] = 0;
	rf_rxBuf[4] = 0;
	reg_dma_rf_rx_addr = (u16)(u32)rf_rxBuf;

	if(payload[0] & MAC_FCF_ACK_REQ_BIT){
		u16 fcf;
		u8  hdrSize;
		u8  frameType;
		bool isDataReq;
		u8  srcAddrMode;
		s32 elapsedUs;
		u32 waitStart;

		rf_ack_buf[7] = payload[2];
		rf_ack_buf[5] = MAC_FRAME_ACKNOWLEDGMENT;

		fcf = payload[0] | (payload[1] << 8);
		hdrSize = tl_zbMacHdrSize(fcf);
		frameType = fcf & MAC_FCF_FRAME_TYPE;

		isDataReq = (frameType == MAC_FRAME_COMMAND
		             && payload[hdrSize] == MAC_CMD_DATA_REQUEST);

		srcAddrMode = 0;
		if((payload[1] & MAC_FCF_SRC_ADDR_BIT) == MAC_FCF_SRC_ADDR_SHORT){
			srcAddrMode = ZB_ADDR_16BIT_DEV_OR_BROADCAST;
		}else if((payload[1] & MAC_FCF_SRC_ADDR_BIT) == MAC_FCF_SRC_ADDR_EXT){
			srcAddrMode = ZB_ADDR_64BIT_DEV;
		}

		if(isDataReq && srcAddrMode){
			if(tl_zbMacPendingDataCheck(srcAddrMode, pSrcAddr, 1) == 0){
				rf_ack_buf[5] |= MAC_FCF_FRAME_PENDING;
			}
		}

		elapsedUs = (reg_system_tick - ackStart) / sysTimerPerUs;
		if(elapsedUs <= MAC_ACK_TURNAROUND_US - 1){
			sleep_us(MAC_ACK_TURNAROUND_US - elapsedUs);
		}

		reg_rf_rx_auto &= ~FLD_RF_RX_AUTO;
		rf_tx_pkt(rf_ack_buf);

		waitStart = reg_system_tick;
		while(!(reg_rf_irq_status & FLD_RF_IRQ_TX)
		      && !(reg_system_tick - waitStart > RF_TX_DONE_TIMEOUT_TICKS));
		reg_rf_irq_status = FLD_RF_IRQ_TX;
		reg_rf_rx_auto |= FLD_RF_RX_AUTO;

		if(fPaEn){
			drv_gpio_write(rf_pa_txen_pin, 0);
			drv_gpio_write(rf_pa_rxen_pin, 1);
		}
		rf_trx_state_set(RF_STATE_RX,
		                 RF_CHAN_TO_FREQ_OFFSET(g_zbInfo.macPib.phyChannelCur));
	}

	reg_dma_rx_rdy0 |= FLD_DMA_CHN_RF_RX;
	zb_macDataRecvHander(p, payload, payloadLen, fAck,
	                     RF_ZIGBEE_PACKET_TIMESTAMP_GET(p),
	                     RF_ZIGBEE_PACKET_RSSI_GET(p));
}

/*
 * The transmit-done interrupt turns the radio round. The transmission is
 * finished, so the busy flag is cleared, the mode is put back to receive, and
 * if the board has an external amplifier its two enables are swapped: transmit
 * off, receive on -- the SDK's ZB_SWTICH_TO_RXMODE(), the mirror of
 * rf_paShutDown. rf_trx_state_set is given the channel as a frequency offset,
 * `5 * channel - 50', 5 to 80 MHz above 2400 for channels 11 to 26; then the
 * MAC is told the frame is away, which is what lets the next one start.
 *
 * BYTE-EXACT since round 588. It was parked at 40 of 112 compiled -O2: the
 * firmware reaches the diagnostics counter by adding 81 into the base register
 * and loading at offset zero, which is what this compiler emits under -Os
 * (thumb_legitimize_address's size path). The whole file compiled -Os from
 * the command line (round 587) still left 31 differing, the constant loads
 * after the loads they pair with where the image has them before; the
 * attribute over an -O2 unit, which is what the vendor's source says, leaves
 * none. A per-function -Os is not the same compilation as a per-file one.
 */
__attribute__((optimize("-Os")))
void rf_tx_irq_handler(void)
{
	rf_busyFlag &= ~TX_BUSY;
	g_sysDiags.macTxIrqCnt++;
	rfMode = RF_MODE_RX;

	if(fPaEn){
		drv_gpio_write(rf_pa_txen_pin, 0);
		drv_gpio_write(rf_pa_rxen_pin, 1);
	}

	rf_trx_state_set(RF_STATE_RX,
	                 RF_CHAN_TO_FREQ_OFFSET(g_zbInfo.macPib.phyChannelCur));
	zb_macDataSendHander();
}
