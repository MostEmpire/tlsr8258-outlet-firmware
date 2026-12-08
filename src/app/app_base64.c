/*
 * app_base64.c -- base64 encoding.
 *
 * The standard alphabet and the standard '=' padding. Passing a null output
 * pointer returns the length the encoding would need, which is how the caller
 * sizes its buffer -- the length is computed before anything else and returned
 * on both paths.
 *
 * Three input bytes become one 24-bit value and four output characters; the
 * remaining one or two bytes are handled separately at the end, padded out to
 * four characters either way.
 *
 * Not byte-exact: 223 of 256, and the reason is register allocation alone.
 * Compared modulo registers both sides have the same 127 instructions in almost
 * the same order (0.898 similar); what differs is which values live in high
 * registers -- the firmware keeps `len - 2' in r10, which is why it materialises
 * -2 and adds rather than subtracting -- and which of `in' and `len' takes which
 * stack slot.
 *
 * Tried: the loop bound as `i + 2 < len' (248 bytes, wrong size), as
 * `len + (-2)', and with `in' and `len' copied into locals first. All three
 * leave exactly the same 223. Public for source linking since round 545.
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
#include "app_base64.h"

#define B64_PAD  '='

/*
 * The inverse of appBase64Alphabet, indexed by `c - B64_FIRST'. Every printable
 * character from '+' to 'z' has an entry, which is why the table starts at '+'
 * rather than at zero: it is the lowest character the alphabet uses, and
 * starting there costs 43 fewer entries than indexing by the raw byte.
 *
 * Two negative values rather than one. -1 is a character that cannot appear in
 * base64 at all; -2 is '=', which is valid but is padding and ends the data.
 * The decoder has to tell those apart, because one is an error and the other is
 * a normal end of input.
 *
 * Entries are 32-bit signed, not bytes -- 320 bytes of flash for what would fit
 * in 80. That is the firmware's own choice; a plain `int' array is what it has.
 */
const s32 appBase64DecodeTable[B64_LAST - B64_FIRST + 1]
		__attribute__((aligned(4))) = {
	 62,  -1,  -1,  -1,  63,  52,  53,  54,   /* +,-./012 */
	 55,  56,  57,  58,  59,  60,  61,  -1,   /* 3456789: */
	 -1,  -1,  -2,  -1,  -1,  -1,   0,   1,   /* ;<=>?@AB */
	  2,   3,   4,   5,   6,   7,   8,   9,   /* CDEFGHIJ */
	 10,  11,  12,  13,  14,  15,  16,  17,   /* KLMNOPQR */
	 18,  19,  20,  21,  22,  23,  24,  25,   /* STUVWXYZ */
	 -1,  -1,  -1,  -1,  -1,  -1,  26,  27,   /* [\]^_`ab */
	 28,  29,  30,  31,  32,  33,  34,  35,   /* cdefghij */
	 36,  37,  38,  39,  40,  41,  42,  43,   /* klmnopqr */
	 44,  45,  46,  47,  48,  49,  50,  51,   /* stuvwxyz */
};

/*
 * Read in full in round 165 and confirmed at the register allocator's ceiling:
 * 256 bytes, the firmware's exact size, with 223 differing. The firmware pins
 * the constant 63 in r12 and walks the input and output with running pointers
 * while keeping the output index separately in r8; this build indexes from the
 * base and rematerialises the mask. Three source forms were tried -- dropping
 * the redundant `& 63' on `v >> 18' (the firmware has no mask there, and none is
 * needed: a 24-bit value shifted right eighteen is already six bits), and
 * hoisting the loop bound into a local -- and all three compile identically.
 *
 * The `& 63' is dropped anyway, because the firmware does not have it and the
 * value cannot exceed 63.
 *
 * Round 585 read the difference more exactly: the instructions and blocks are
 * the image's, and what differs is which values are spilled. The image keeps
 * `out' in r4 and spills `in' and `len'; this build keeps `len' in r4 and
 * spills `out' and `in'. All 24 orders of the four declarations give 223 or
 * 204; `o' is declared before `i' for the 204 (it renames the loop registers
 * the image's way but still spills the wrong pair), and
 * computing the size in both return statements (233) or after the null test
 * (223) does not move it.
 *
 * Remaining difference is compiler-only (round 590): which arguments spill,
 * and len - 2 formed as subs #2 here, mov #2/neg/add in the image.
 */
u32 app_base64Encode(char *out, const u8 *in, u32 len)
{
	u32 outLen = ((len + 2) / 3) * 4;
	int o;
	int i;
	u32 v;

	if(out == 0){
		return outLen;
	}

	o = 0;
	for(i = 0; i < (int)len - 2; i += 3){
		v = (in[i] << 16) | (in[i + 1] << 8) | in[i + 2];

		out[o] = appBase64Alphabet[v >> 18];
		out[o + 1] = appBase64Alphabet[(v >> 12) & 63];
		out[o + 2] = appBase64Alphabet[(v >> 6) & 63];
		out[o + 3] = appBase64Alphabet[v & 63];
		o += 4;
	}

	if(len - i == 1){
		v = in[i];
		out[o] = appBase64Alphabet[v >> 2];
		out[o + 1] = appBase64Alphabet[(v & 3) << 4];
		out[o + 2] = B64_PAD;
		out[o + 3] = B64_PAD;
	}else if(len - i == 2){
		v = (in[i] << 8) | in[i + 1];
		out[o] = appBase64Alphabet[v >> 10];
		out[o + 1] = appBase64Alphabet[(v >> 4) & 63];
		out[o + 2] = appBase64Alphabet[(v & 15) << 2];
		out[o + 3] = B64_PAD;
	}

	return outLen;
}

/*
 * app_base64Decode at 0x14334, 332 bytes -- read but not yet reconstructed.
 *
 * Its signature mirrors the encoder's: (u8 *out, const u8 *in, u32 len), and a
 * null `out' is the size query. Where the encoder returns ((len + 2) / 3) * 4,
 * this returns **((len + 3) / 4) * 3** -- the same arithmetic run backwards, and
 * an upper bound rather than the exact answer, since padding is not known until
 * the input is read. A zero length returns 0 without touching anything.
 *
 * The decode proper gathers four characters at a time into a stack quad. Each
 * character is biased by 43 and range-checked against 79 before indexing
 * appBase64DecodeTable, which is exactly the table's domain -- '+' through 'z'
 * -- so the bounds check and the table's shape agree, and a character outside it
 * is rejected without ever touching memory.
 *
 * Three exits assemble the output: a full quad writes three bytes, and the two
 * padded forms write two and one, each after checking that the trailing bits
 * that ought to be zero are. Anything else returns -1. That validation is
 * stricter than most decoders bother with: a quad ending "=" whose penultimate
 * character carries low bits set is rejected rather than silently truncated.
 *
 * The counter counts **padding**. `negs r5, r0' sets carry exactly when r0 is
 * zero, and the instruction after it is an add-with-carry, so the pair computes
 * `r5 = (table[c] + 2 == 0)' -- true only for '=', whose table entry is -2. The
 * three exits then read straight off: no padding writes three bytes, one writes
 * two, two writes one.
 *
 * Characters the table rejects are *skipped*, not fatal: the quad index only
 * advances on a character that decodes, so whitespace and newlines inside the
 * input are tolerated. Only running out of input mid-quad returns -1.
 *
 * Round 587, measured and not kept (332 bytes, 272 differing, stays): the
 * image tests the padding count 1, then 2, then 0 -- the compare tree GCC
 * builds for a three-case switch -- and compares the quad index unsigned.
 * Written as `switch(pads)' the order is the image's but the function is 316
 * bytes (279); with an int index as well 320 (249). Both keep a walking
 * pointer for `in[i - 1]' where the image recomputes in + i - 1 each time,
 * and share the zero-length return with the final one where the image has
 * its own; no spelling tried (u16 or int index, the pointer arithmetic
 * written out, the length test dropped or reordered) gives both back.
 *
 * Remaining difference is compiler-only (round 590): the pads compare order,
 * in + i - 1 recomputed vs a walking pointer, and the shared zero return.
 */

s32 app_base64Decode(u8 *out, const u8 *in, u32 len)
{
	s32 quad[4];
	u32 outLen = 0;
	u32 i = 0;
	int j;
	int pads;
	u32 v24;

	if(out == 0){
		return ((len + 3) / 4) * 3;
	}
	if(len == 0){
		return 0;
	}

	while(i < len){
		i++;
		j = 0;
		pads = 0;

		for(;;){
			u8  c = in[i - 1];
			/*
			 * The biased character is a zero-extended byte compared signed
			 * (0x14374: subs #43, lsl/lsr 24, cmp #79, tjgt). Bytes 0xab..0xff
			 * therefore bias to 128..212 and are skipped. As an s8, which this
			 * source used until round 577, they went negative, passed the
			 * bound and indexed before the start of the table.
			 */
			int b;
			s32 v = -1;

			if(c > B64_FIRST - 1){
				b = (u8)(c - B64_FIRST);
				if(b <= B64_LAST - B64_FIRST){
					v = appBase64DecodeTable[b];
				}
			}

			quad[j] = v;

			if(v != -1){
				if(v + 2 == 0){
					pads++;
				}
				j++;
			}

			if(j > 3){
				break;
			}
			if(len <= i){
				return -1;
			}
			i++;
		}

		if(pads == 0){
			v24 = (quad[0] << 18) | (quad[1] << 12) |
			      (quad[2] << 6) | quad[3];
			out[outLen] = v24 >> 16;
			out[outLen + 1] = v24 >> 8;
			out[outLen + 2] = v24;
			outLen += 3;
		}else if(pads == 1){
			if(quad[3] + 2 != 0){ return -1; }
			if(quad[2] & 3){ return -1; }
			v24 = (quad[0] << 10) | (quad[1] << 4) | (quad[2] >> 2);
			out[outLen] = v24 >> 8;
			out[outLen + 1] = v24;
			outLen += 2;
		}else if(pads == 2){
			if(quad[3] + 2 != 0){ return -1; }
			if(quad[2] + 2 != 0){ return -1; }
			if(quad[1] & 15){ return -1; }
			out[outLen] = (quad[0] << 2) | (quad[1] >> 4);
			outLen += 1;
		}else{
			return -1;
		}
	}

	return outLen;
}
