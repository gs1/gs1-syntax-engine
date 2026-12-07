/**
 * GS1 Barcode Syntax Engine
 *
 * @author Copyright (c) 2021-2026 GS1 AISBL.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 *
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 */

/*
 *  This harness fuzzes a complete custom Syntax Dictionary: the input is loaded
 *  as the active AI table and the engine is then driven against it. This covers
 *  the per-line parser, the cross-entry loader invariants (sortedness,
 *  uniqueness), and the downstream use of a hostile table.
 *
 */

#define _POSIX_C_SOURCE 200809L	// For fmemopen(), which the library itself does not use

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gs1encoders.h"
#include "enc-private.h"
#include "ai.h"
#include "dl.h"
#include "syn.h"


// Exercise every dictionary-dependent output path for one AI data string, with
// data titles both excluded from and included in the HRI, so that a hostile
// dictionary cannot drive any output buffer past its bounds undetected
static void drive(gs1_encoder* const ctx, const char* const aidata) {

	char **out;
	int t;

	if (!gs1_encoder_setAIdataStr(ctx, aidata))
		return;

	gs1_encoder_getAIdataStr(ctx);
	gs1_encoder_getDLuri(ctx, NULL);
	gs1_encoder_getDLignoredQueryParams(ctx, &out);

	for (t = 0; t <= 1; t++) {			// HRI without and with data titles
		gs1_encoder_setIncludeDataTitlesInHRI(ctx, t);
		gs1_encoder_getHRI(ctx, &out);
	}

}


int LLVMFuzzerTestOneInput(const uint8_t* const buf, size_t len) {

	static gs1_encoder *ctx = NULL;
	FILE *fp;
	struct aiEntry *sd;
	const struct aiEntry *e;
	unsigned int cfg = 0;
	size_t i;

	if (!ctx) {
		ctx = gs1_encoder_init_ex(NULL, NULL);
		assert(ctx);
	}

	if (len < 1 || len > 512*1024)
		return 0;

	/*
	 *  Load the fuzzed dictionary from memory and install it as the active AI
	 *  table. A malformed dictionary is rejected at load; an inconsistent one
	 *  causes setAItable to revert to the embedded table (freeing sd). Either
	 *  way there is nothing further to exercise.
	 *
	 */
	fp = fmemopen((void *)(uintptr_t)buf, len, "r");
	if (!fp)
		return 0;
	sd = gs1_loadSyntaxDictionaryFromFile(ctx, fp);
	fclose(fp);
	if (!sd)
		return 0;

	// We reuse one ctx across runs; setAItable is call-once, so release the
	// key-qualifiers it populated on the previous load before re-invoking it
	gs1_freeDLkeyQualifiers(ctx);
	if (!gs1_setAItable(ctx, sd))
		return 0;

	/*
	 *  Per-entry structural invariants: even on hostile input the parser must
	 *  never produce entries that violate these contracts.
	 *
	 */
	for (e = ctx->aiTable; *e->aiFirst; e++) {

		int p;

		if (e->ailen < MIN_AI_LEN || e->ailen > MAX_AI_LEN) {
			fprintf(stderr, "\nailen=%d out of range for AI '%.*s'\n", e->ailen, MAX_AI_LEN, e->aiFirst);
			__builtin_trap();
		}

		if (e->aiLastDigit < e->aiFirst[e->ailen - 1] || e->aiLastDigit > '9') {
			fprintf(stderr, "\nRange ends at '%c' for AI '%.*s'\n",
				e->aiLastDigit, e->ailen, e->aiFirst);
			__builtin_trap();
		}

		if (!gs1_allDigits((const uint8_t*)e->aiFirst, e->ailen)) {
			fprintf(stderr, "\nNon-digit within ailen=%d for AI '%.*s'\n",
				e->ailen, e->ailen, e->aiFirst);
			__builtin_trap();
		}

		for (p = 0; p < MAX_SPEC_COMPONENTS && e->spec[p].cset != cset_none; p++) {

			if (e->spec[p].min > e->spec[p].max) {
				fprintf(stderr, "\nmin=%d > max=%d in component %d of AI '%.*s'\n",
					e->spec[p].min, e->spec[p].max, p, e->ailen, e->aiFirst);
				__builtin_trap();
			}

			if (e->spec[p].cset > cset_Z) {
				fprintf(stderr, "\ncset=%d invalid in component %d of AI '%.*s'\n",
					e->spec[p].cset, p, e->ailen, e->aiFirst);
				__builtin_trap();
			}

		}

		if (p >= MAX_SPEC_COMPONENTS) {
			fprintf(stderr, "\n%d components exceed MAX_SPEC_COMPONENTS for AI '%.*s'\n", p, e->ailen, e->aiFirst);
			__builtin_trap();
		}

	}

	// Derive configuration from input content without consuming any bytes
	for (i = 0; i < len; i++)
		cfg = (cfg * 31 + buf[i]) & 0xFFFF;	// Bits 0-15 are used; masking avoids wraparound without changing them
	gs1_encoder_setPermitUnknownAIs(ctx, cfg & 1);
	gs1_encoder_setIncludeDataTitlesInHRI(ctx, (cfg >> 1) & 1);
	gs1_encoder_setValidationEnabled(ctx, gs1_encoder_vREQUISITE_AIS, (cfg >> 2) & 1);
	gs1_encoder_setValidationEnabled(ctx, gs1_encoder_vMUTEX_AIS, (cfg >> 3) & 1);

	// Fixed, representative inputs against the fuzzed table
	drive(ctx, "(01)12345678901231(10)ABC123(21)XYZ(8200)https://a.example/x");
	drive(ctx, "(3100)123456(3925)12599(00)123456789012345675");

	/*
	 *  Build data strings from the table's own AIs so their lengths, linters
	 *  and attributes are exercised. Digits satisfy every CSET structurally.
	 *  Two passes: the first AI of each range with minimum component lengths,
	 *  then its last AI with maximum lengths so that,
	 *  combined with long data titles from a hostile dictionary, the output
	 *  builders (e.g. HRI) are driven toward their buffer limits.
	 *
	 */
	{
		int maxfill;

		for (maxfill = 0; maxfill <= 1; maxfill++) {

			char data[MAX_DATA+1];
			size_t n = 0;
			int count = 0;

			for (e = ctx->aiTable; *e->aiFirst && count < MAX_AIS; e++, count++) {

				char piece[2 + MAX_AI_LEN + MAX_SPEC_COMPONENTS*UINT8_MAX + 1];	// aiComponent.max is uint8_t
				size_t pn = 0;
				int p;

				piece[pn++] = '(';
				memcpy(piece + pn, e->aiFirst, e->ailen);
				pn += e->ailen;
				if (maxfill)
					piece[pn - 1] = e->aiLastDigit;	// Last AI of the range
				piece[pn++] = ')';

				for (p = 0; p < MAX_SPEC_COMPONENTS && e->spec[p].cset != cset_none; p++) {
					int L = maxfill ? e->spec[p].max
							: (e->spec[p].min ? e->spec[p].min : 1);
					while (L-- > 0)
						piece[pn++] = '1';
				}

				if (n + pn >= sizeof(data))
					break;
				memcpy(data + n, piece, pn);
				n += pn;

			}
			data[n] = '\0';

			drive(ctx, data);

		}
	}

	// Scan-data parsing (AI syntax and DL URI) against the fuzzed table
	gs1_encoder_setScanData(ctx, "]d2(01)12345678901231(21)ABC");
	gs1_encoder_setScanData(ctx, "]d1https://id.gs1.org/01/12345678901231/21/XYZ");

	return 0;

}
