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


#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>					// IWYU pragma: keep
#include <string.h>

#include "gs1encoders.h"
#include "enc-private.h"
#include "syn.h"
#include "tr.h"
#include "syntax/gs1syntaxdictionary.h"


// Initial sizes of the entry table and the spec store, which grow to fit the dictionary
#ifndef AI_TABLE_INITIAL_CAPACITY
#define AI_TABLE_INITIAL_CAPACITY 256
#endif
#ifndef SPEC_TABLE_INITIAL_CAPACITY
#define SPEC_TABLE_INITIAL_CAPACITY 128
#endif
#define MAX_SD_ENTRY_LEN 150

// Entries hold strictly ascending AIs, so there are at most as many as there are AIs, plus the terminator
#define AI_TABLE_MAX_ENTRIES (100 + 1000 + 10000 + 1)
GS1_ENCODERS_STATIC_ASSERT(MIN_AI_LEN == 2 && MAX_AI_LEN == 4);	// The AIs counted by AI_TABLE_MAX_ENTRIES
GS1_ENCODERS_STATIC_ASSERT(AI_TABLE_MAX_ENTRIES <= INT16_MAX);	// Entry offsets are returned as int16_t

// A spec in the store; an entry points to its components, which are its first member
struct specSlot {
	struct aiComponent comps[MAX_SPEC_COMPONENTS];
};


#define error_v(...) do {			\
	SET_ERR_V(__VA_ARGS__);			\
	goto fail;				\
} while(0)

#define error(x) do {				\
	SET_ERR(x);				\
	goto fail;				\
} while(0)


#ifndef EXCLUDE_SYNTAX_DICTIONARY_LOADER

static int processComponent(gs1_encoder* const ctx, char* const component, struct aiComponent* const comp) {

	const char *token, *p;
	char *saveptr = NULL;
	int numlinters, linter;
	size_t len;

	// First component is the format specification, which callers guarantee starts the component
	token = component;
	p = gs1_strtok_r(component, ",", &saveptr);
	assert(p == token);	// Not token = gs1_strtok_r(), which -Wnull-dereference flags under NDEBUG
	p = token;
	len = strlen(p);
	comp->opt = (*p == '[') ? OPT : MAN;		// Component is optional
	if (comp->opt == OPT) {		// Find the ending ']'
		if (*(p+len-1) != ']')
			error_v(FORMAT_SPEC_FOR_OPT_COMPONENT_MISSING_RT_SQ_BRACKET, token);
		p++;
		len -= 2;	// Length does not include closing ']'
	}
	switch (*p) {
		case 'X': comp->cset = cset_X;    break;
		case 'N': comp->cset = cset_N;    break;
		case 'Y': comp->cset = cset_Y;    break;
		case 'Z': comp->cset = cset_Z;    break;
		default:  error_v(UNKNOWN_CHARACTER_SET, *p);
	}

	if (len < 2)
		error_v(FORMAT_SPEC_TOO_SHORT, token);

	p++; len--;

	if (*p >= '1' && *p <= '9') {		// e.g. X12 or [X12]

		if (len > 2) {
			error_v(AI_LENGTH_TOO_LONG, token);
		} else if (len == 2) {
			if (*(p+1) < '0' || *(p+1) > '9')
				error_v(AI_LENGTH_IS_NOT_A_NUMBER, token);
			comp->min = comp->max = (uint8_t)((*p - '0') * 10 + (*(p+1) - '0'));
		} else {			/* len == 1 */
			comp->min = comp->max = (uint8_t)(*p - '0');
		}

	} else if (len >= 3 && *p == '.' && *(p+1) == '.' &&
		   *(p+2) >= '1' && *(p+2) <= '9' ) {		// e.g. X..20 or [X..20]

		p += 2; len -= 2;

		comp->min = 1;
		if (len > 2) {
			error_v(AI_LENGTH_TOO_LONG, token);
		} else if (len == 2) {
			if (*(p+1) < '0' || *(p+1) > '9')
				error_v(AI_LENGTH_IS_NOT_A_NUMBER, token);
			comp->max = (uint8_t)((*p - '0') * 10 + (*(p+1) - '0'));
		} else {			/* len == 1 */
			comp->max = (uint8_t)(*p - '0');
		}

	} else {
		error_v(UNRECOGNISED_FORMAT_SPECIFICATION, token);
	}

	// Remaining tokens are the names of linters
	numlinters = 0;
	while ((token = gs1_strtok_r(NULL, ",", &saveptr)) != NULL) {

		if (numlinters >= MAX_LINTERS - 1)
			error_v(NUMBER_OF_LINTERS_EXCEEDS_IMPL_LIMIT, component);

		if ((comp->linters[numlinters] = gs1_linter_from_name(token)) == NULL)
			error_v(UNKNOWN_LINTER, token);

		numlinters++;

	}
	for (linter = numlinters; linter < MAX_LINTERS; linter++)
		comp->linters[linter] = NULL;

	return 0;  // Success

fail:
	return -1;

}

// Validate that an attribute value references only well-formed AIs: 1+ leading
// digits optionally followed by trailing 'n' wildcards (e.g. "310n"), matching
// the form the runtime's prefix-based template matching expects
static bool validAttrAIrefs(const char* val, const char* seps) {
	for (;;) {
		size_t n = strcspn(val, seps);
		size_t leading_digits;
		if (n < MIN_AI_LEN || n > MAX_AI_LEN)
			return false;
		leading_digits = strspn(val, "0123456789");
		if (leading_digits < 1 || leading_digits + strspn(val + leading_digits, "n") != n)
			return false;
		val += n;
		if (*val == '\0')
			return true;
		val++;					// Skip separator
	}
}

// A loaded entry owns its strings, which are const only so that the embedded table can be
static void freeEntryStrings(struct aiEntry* const entry) {
	GS1_ENCODERS_FREE((void*)entry->attrs);
	entry->attrs = NULL;
	GS1_ENCODERS_FREE((void*)entry->title);
	entry->title = NULL;
}

// Lexically compare the first AI of an entry with the last AI of another; an AI precedes any longer AI that it prefixes
static int compareFirstWithLastAI(const struct aiEntry* const a, const struct aiEntry* const b) {
	char bLast[MAX_AI_LEN];
	int cmp;
	memcpy(bLast, b->aiFirst, b->ailen);
	bLast[b->ailen - 1] = b->aiLastDigit;
	cmp = memcmp(a->aiFirst, bLast, a->ailen < b->ailen ? a->ailen : b->ailen);
	return cmp != 0 ? cmp : a->ailen - b->ailen;
}

static __ATTR_PURE bool sameComponents(const struct aiComponent* a, const struct aiComponent* b) {
	int linter;
	for (;; a++, b++) {
		if (a->cset != b->cset || a->min != b->min || a->max != b->max || a->opt != b->opt)
			return false;
		for (linter = 0; linter < MAX_LINTERS; linter++)
			if (a->linters[linter] != b->linters[linter])
				return false;
		if (a->cset == cset_none)	// Both specs end here
			return true;
	}
}

// The caller provides room for an entry after *entry, and a spec after the newest
static int parseSyntaxDictionaryEntry(gs1_encoder* const ctx, const char* const line, const struct aiEntry* const sd, struct specSlot* const specStore, struct aiEntry** const entry) {

	const struct aiComponent* const prevSpec = *entry != sd ? (*entry)[-1].spec : NULL;	// The newest spec, if any
	struct aiComponent spec[MAX_SPEC_COMPONENTS];
	char *token;
	char *saveptr = NULL;
	char *p;
	size_t len, vlen;
	int numcomps, comp;
	char buf[MAX_AI_ATTR_LEN + 2] = { 0 };
	char linebuf[MAX_SD_ENTRY_LEN + 1] = { 0 };

	*(*entry)->aiFirst = '\0';
	(*entry)->aiLastDigit = '\0';
	(*entry)->ailen = 0;
	(*entry)->spec = NULL;
	(*entry)->attrs = NULL;
	(*entry)->title = NULL;
	(*entry)->fnc1 = DO_FNC1;
	(*entry)->dlDataAttr = NO_DATA_ATTR;

	len = strlen(line);
	if (len > MAX_SD_ENTRY_LEN)
		error(ENTRY_TOO_LONG);

	// Do nothing with empty and comment-only lines
	memcpy(linebuf, line, len + 1);			// Includes NULL
	token = gs1_strtok_r(linebuf, " \t", &saveptr);
	if (!token || *token == '#')
		return 0;

	// Initial token should be an AI or an AI range
	len = strlen(token);
	if ((p = strchr(token, '-')) != NULL) {

		if (len < MIN_AI_LEN*2+1 || len > MAX_AI_LEN*2+1)
			error(AI_RANGE_HAS_WRONG_WIDTH);

		if ((len%2 != 1) || ((size_t)(p - token) != len/2))
			error(AIS_IN_RANGE_MUST_HAVE_EQUAL_WIDTH);

		if (strspn(token, "0123456789") != len/2 ||
		    strspn(token + len/2+1, "0123456789") != len/2)
			error(AIS_MUST_BE_NUMERIC);

		if (memcmp(token, token + len/2+1, len/2-1) != 0)
			error(AI_RANGE_PARTS_MAY_ONLY_DIFFER_IN_LAST_DIGIT);

		if (*(token + len/2-1) >= *(token + len-1))
			error(AI_RANGE_END_MUST_EXCEED_RANGE_START);

		memcpy((*entry)->aiFirst, token, len/2);
		(*entry)->aiLastDigit = *(token + len-1);
		(*entry)->ailen = (uint8_t)len/2;

	} else {

		if (len < MIN_AI_LEN || len > MAX_AI_LEN)
			error(AI_HAS_WRONG_WIDTH);

		if (strspn(token, "0123456789") != len)
			error(AI_MUST_BE_NUMERIC);

		memcpy((*entry)->aiFirst, token, len);
		(*entry)->aiLastDigit = *(token + len-1);
		(*entry)->ailen = (uint8_t)len;

	}

	// The Syntax Dictionary is sorted, so each AI must lexically exceed the last AI of
	// its predecessor; this also rejects duplicates and overlaps and underpins the binary search
	if (*entry != sd && compareFirstWithLastAI(*entry, &(*entry)[-1]) <= 0)
		error(AIS_MUST_BE_IN_ASCENDING_ORDER);

	token = gs1_strtok_r(NULL, " \t", &saveptr);
	if (!token)
		error(TRUNCATED_AFTER_AI);

	/*
	 *  There may be multiple whitespace-separated, tokenised flags. If the
	 *  token has exclusively flag characters then process as such.
	 *
	 */
	while (token[strspn(token, "*?!\"$%&'()+,-./:;<=>@[\\]^_`{|}~")] == '\0') {

		// '*' => no FNC1 indicator flag
		if (strchr(token, '*'))
			(*entry)->fnc1 = NO_FNC1;

		// '!' => designated GS1 identification key indicator flag
		// Note: There is no action for this at the moment

		// '?' => permit GS1 DL URI data attribute indicator flag
		if (strchr(token, '?'))
			(*entry)->dlDataAttr = DL_DATA_ATTR;

		token = gs1_strtok_r(NULL, " \t", &saveptr);
		if (!token)
			error(TRUNCATED_AFTER_FLAGS);

	}

	// Read and process the AI components
	numcomps = 0;
	while (token && ((*token >= 'A' && *token <= 'Z') || *token == '[')) {
		if (numcomps >= MAX_SPEC_COMPONENTS - 1)
			error(NUMBER_OF_AI_COMPONENTS_EXCEEDS_IMPL);

		if (processComponent(ctx, (char*)token, &spec[numcomps]) < 0)
			goto fail;

		numcomps++;
		token = gs1_strtok_r(NULL, " \t", &saveptr);
	}
	if (numcomps == 0)
		error(AI_IS_MISSING_COMPONENTS);

	// Sanity checks over the components to avoid specifications that are ambiguous
	for (comp = 0; comp < MAX_SPEC_COMPONENTS; comp++) {
		static const struct aiComponent filler = { .cset = cset_none, .opt = MAN };
		struct aiComponent* const c = &spec[comp];
		if (comp >= numcomps) {
			*c = filler;
			continue;
		}
		if (comp < numcomps-1 && c->min != c->max)
			error(ONLY_FINAL_COMPONENT_MAY_HAVE_VARIABLE_LENGTH);
		if (comp > 0 && c->opt == MAN && (c-1)->opt == OPT)
			error(MANDATORY_COMPONENT_CANNOT_FOLLOW_OPTIONAL_COMPONENTS);
	}

	// '*' means no FNC1 separator; predefined length must therefore be known.
	// Exempt AIs whose value length is derived from the value (e.g. AI 23).
	if ((*entry)->fnc1 == NO_FNC1 &&
	    !((*entry)->ailen == 2 && gs1_aiPrefixHasDerivedLength((*entry)->aiFirst)))
		for (comp = 0; comp < numcomps; comp++)
			if (spec[comp].min != spec[comp].max || spec[comp].opt == OPT)
				error(NO_FNC1_AI_MUST_BE_PREDEFINED_LENGTH);

	// Total value length must fit the implementation limit that bounds the
	// output lines (see OUTSTR_HRI)
	for (comp = 0, vlen = 0; comp < numcomps; comp++)
		vlen += spec[comp].max;
	if (vlen > MAX_AI_VALUE_LEN)
		error_v(AI_VALUE_LENGTH_EXCEEDS_IMPL, MAX_AI_VALUE_LEN);

	// Share the previous entry's spec if it is the same, otherwise store a new one after it
	if (prevSpec && sameComponents(prevSpec, spec)) {
		(*entry)->spec = prevSpec;
	} else {
		const size_t slot = prevSpec ? (size_t)((const struct specSlot*)prevSpec - specStore) + 1 : 0;
		memcpy(specStore[slot].comps, spec, sizeof(spec));
		(*entry)->spec = specStore[slot].comps;
	}

	// Read the key/value attributes until the title delimiter
	p = buf;
	while (token && strcmp(token, "#") != 0) {

		char *q;
		size_t toklen;

		if ((q = strchr(token, '=')) != NULL) {		// e.g. dlpkey=1,2,3

			if (token == q)
				error(ATTRIBUTE_NAME_REQUIRED_ON_LHS_OF_ASSIGNMENT);

			*q = '\0';
			if (token[strspn(token, "abcdefghijklmnopqrstuvwxyz")] != '\0')
				error(ATTRIBUTE_NAME_CONTAINS_ILLEGAL_CHARACTERS);
			*q = '=';

			if ((q+1)[strspn(q+1, "abcdefghijklmnopqrstuvwxyz0123456789-+_,|")] != '\0')
				error(ATTRIBUTE_VALUE_CONTAINS_ILLEGAL_CHARACTERS);

			if (*(q+1) == '\0')
				error(ATTRIBUTE_VALUE_REQUIRED_ON_RHS_OF_ASSIGNMENT);

			// ex=, req= and dlpkey= reference AIs, which must be well-formed
			// (separators differ: ex by ',', req by ',' and '+', dlpkey by ',' and '|')
			if (q-token == 2 && memcmp(token, "ex", 2) == 0) {
				if (!validAttrAIrefs(q+1, ","))
					error(ATTRIBUTE_AI_IS_NOT_WELL_FORMED);
			} else if (q-token == 3 && memcmp(token, "req", 3) == 0) {
				if (!validAttrAIrefs(q+1, ",+"))
					error(ATTRIBUTE_AI_IS_NOT_WELL_FORMED);
			} else if (q-token == 6 && memcmp(token, "dlpkey", 6) == 0) {
				if (!validAttrAIrefs(q+1, ",|"))
					error(ATTRIBUTE_AI_IS_NOT_WELL_FORMED);
			}

		} else {					// e.g. dlpkey

			if (token[strspn(token, "abcdefghijklmnopqrstuvwxyz")] != '\0')
				error(SINGLETON_ATTRIBUTE_NAME_CONTAINS_ILLEGAL_CHARACTERS);

		}

		toklen = strlen(token);
		if (toklen >= sizeof(buf) - (size_t)(p-buf) - 1)
			error(ATTRIBUTES_TOO_LONG);
		memcpy(p, token, toklen);
		p += toklen;
		*p++ = ' ';

		token = gs1_strtok_r(NULL, " \t", &saveptr);

	}
	if (p != buf)
		*(p-1) = '\0';			// Chop final space
	(*entry)->attrs = gs1_strdup_alloc(buf);
	if (!(*entry)->attrs)
		error(FAILED_TO_ALLOCATE_MEMORY_FOR_ATTRS);

	// Read until the end of line for the title
	token = gs1_strtok_r(NULL, "", &saveptr);
	if (token) {

		if (strlen(token) > MAX_AI_TITLE_LEN)
			error_v(AI_TITLE_TOO_LONG, MAX_AI_TITLE_LEN);

		if (token[strspn(token, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz01234567890#()-+,./²³ ")] != '\0')
			error(TITLE_CONTAINS_ILLEGAL_CHARACTERS);

		(*entry)->title = gs1_strdup_alloc(token);
		if (!(*entry)->title)
			error(FAILED_TO_ALLOCATE_MEMORY_FOR_TITLE);

	} else {
		(*entry)->title = gs1_strdup_alloc("");
		if (!(*entry)->title)
			error(FAILED_TO_ALLOCATE_MEMORY_FOR_TITLE);
	}

	// Prepare the next entry
	(*entry)++;
	*(*entry)->aiFirst = '\0';

	return (int16_t)( (*entry) - sd);

fail:
	*(*entry)->aiFirst = '\0';
	freeEntryStrings(*entry);
	return -1;

}

// Point each run of entries at its spec, given the entry that starts each run
static void pointRuns(struct aiEntry* const entries, const size_t used, const struct specSlot* const specs, const int16_t* const runStart, const size_t nspecs) {

	size_t s, i;

	for (s = 0; s < nspecs; s++) {
		const size_t runEnd = s + 1 < nspecs ? (size_t)runStart[s + 1] : used;
		for (i = (size_t)runStart[s]; i < runEnd; i++)
			entries[i].spec = specs[s].comps;
	}

}

// Move the specs and their run starts into larger stores, re-pointing the entries to the moved specs
static bool growSpecs(struct specSlot** const specs, int16_t** const runStart, size_t* const specCap, struct aiEntry* const entries, const size_t used) {

	struct specSlot* const grown = GS1_ENCODERS_MALLOC(*specCap * 2 * sizeof(struct specSlot));
	int16_t* const grownRuns = GS1_ENCODERS_MALLOC(*specCap * 2 * sizeof(int16_t));

	if (!grown || !grownRuns) {
		if (grown) GS1_ENCODERS_FREE(grown);
		if (grownRuns) GS1_ENCODERS_FREE(grownRuns);
		return false;
	}
	memcpy(grown, *specs, *specCap * sizeof(struct specSlot));
	memcpy(grownRuns, *runStart, *specCap * sizeof(int16_t));
	pointRuns(entries, used, grown, grownRuns, *specCap);
	GS1_ENCODERS_FREE(*specs);
	GS1_ENCODERS_FREE(*runStart);
	*specs = grown;
	*runStart = grownRuns;
	*specCap *= 2;
	return true;

}

// A loaded AI table is a single allocation, freed through its first entry: the
// entries, one for each AI or AI range, then the specs that they point to, one
// for each run of consecutive entries having the same components
// cppcheck-suppress staticFunction ; used by the syn fuzzer
struct aiEntry* gs1_loadSyntaxDictionaryFromFile(gs1_encoder* const ctx, FILE* const fp) {

	// cppcheck-suppress unusedStructMember ; c exists only to offset x by the alignment
	struct gs1_alignof_spec { char c; struct specSlot x; };	// Offset of x is a spec's alignment, without C11's _Alignof

	char buf[MAX_SD_ENTRY_LEN + 2];		// fgets includes "\n\0"
	size_t linenum, cap = AI_TABLE_INITIAL_CAPACITY, specCap = SPEC_TABLE_INITIAL_CAPACITY, nspecs = 0;
	struct aiEntry *entries, *pos;
	struct specSlot *specs = NULL;
	int16_t *runStart = NULL;

	entries = GS1_ENCODERS_MALLOC(cap * sizeof(struct aiEntry));
	if (!entries)
		error(FAILED_TO_ALLOCATE_AI_TABLE);
	entries[0].aiFirst[0] = '\0';
	entries[0].attrs = NULL;
	entries[0].title = NULL;

	specs = GS1_ENCODERS_MALLOC(specCap * sizeof(struct specSlot));
	runStart = GS1_ENCODERS_MALLOC(specCap * sizeof(int16_t));
	if (!specs || !runStart)
		error(FAILED_TO_ALLOCATE_AI_TABLE);

	pos = entries;
	linenum = 1;
	while (fgets(buf, sizeof(buf), fp)) {
		const size_t buflen = strlen(buf);		// May be 0 on a NUL-led line
		if (buflen > 0 && buf[buflen-1] != '\n' && !feof(fp))
			error_v(SYNTAX_DICTIONARY_LINE_EXCEEDS_IMPL, (int)linenum, MAX_SD_ENTRY_LEN);
		buf[strcspn(buf, "\r\n")] = 0;		/* Chop linefeed and newline */

		// Make room for an entry followed by the terminator, and for a new spec
		if ((size_t)(pos - entries) + 1 >= cap) {
			const size_t used = (size_t)(pos - entries);
			struct aiEntry* const grown = GS1_ENCODERS_REALLOC(entries, cap * 2 * sizeof(struct aiEntry));
			if (!grown)
				error(FAILED_TO_ALLOCATE_AI_TABLE);
			entries = grown;
			pos = entries + used;
			cap *= 2;
		}
		if (nspecs >= specCap && !growSpecs(&specs, &runStart, &specCap, entries, (size_t)(pos - entries)))
			error(FAILED_TO_ALLOCATE_AI_TABLE);

		{
			const struct aiEntry* const before = pos;
			if (parseSyntaxDictionaryEntry(ctx, buf, entries, specs, &pos) < 0) {
				const gs1_encoder_err_t err = ctx->err;
				char errbuf[sizeof(ctx->errMsg)];
				size_t len;
				memcpy(errbuf, ctx->errMsg, sizeof(errbuf));
				len = strlen(errbuf);
				if (len > sizeof(ctx->errMsg) - 50) len = sizeof(ctx->errMsg) - 50;
				SET_ERR_V(SYNTAX_DICTIONARY_LINE_ERROR, (int)linenum, (int)len, errbuf);
				if (err == gs1_encoder_eFAILED_TO_ALLOCATE_MEMORY_FOR_ATTRS || err == gs1_encoder_eFAILED_TO_ALLOCATE_MEMORY_FOR_TITLE)
					ctx->err = err;		// Running out of memory is not a fault on the line
				goto fail;
			}
			if (pos != before && (nspecs == 0 || before->spec != specs[nspecs - 1].comps))
				runStart[nspecs++] = (int16_t)(before - entries);	// The entry starts a run with a new spec
		}
		assert((size_t)(pos - entries) < AI_TABLE_MAX_ENTRIES);
		linenum++;
	}

	// Resize to the entries and terminator, followed by the specs that they are re-pointed to
	{
		const size_t align = offsetof(struct gs1_alignof_spec, x);
		const size_t used = (size_t)(pos - entries);
		const size_t specsAt = ((used + 1) * sizeof(struct aiEntry) + align - 1) / align * align;
		struct specSlot *tail;
		struct aiEntry* const table = GS1_ENCODERS_REALLOC(entries, specsAt + nspecs * sizeof(struct specSlot));

		if (!table)
			error(FAILED_TO_ALLOCATE_AI_TABLE);
		entries = table;
		tail = (struct specSlot*)(void*)((char*)table + specsAt);
		memcpy(tail, specs, nspecs * sizeof(struct specSlot));
		pointRuns(entries, used, tail, runStart, nspecs);
	}
	GS1_ENCODERS_FREE(specs);
	GS1_ENCODERS_FREE(runStart);

	return entries;

fail:
	if (entries) {
		gs1_freeSyntaxDictionaryEntries(ctx, entries);
		GS1_ENCODERS_FREE(entries);
	}
	if (specs)
		GS1_ENCODERS_FREE(specs);
	if (runStart)
		GS1_ENCODERS_FREE(runStart);
	return NULL;

}


struct aiEntry* gs1_loadSyntaxDictionary(gs1_encoder* const ctx, const char* const fname) {

	FILE *fp;
	struct aiEntry *sd;

	fp = fopen(fname, "r");
	if (fp == NULL) {
		SET_ERR_V(CANNOT_READ_FILE, fname);
		return NULL;
	}

	sd = gs1_loadSyntaxDictionaryFromFile(ctx, fp);

	fclose(fp);

	return sd;

}

#undef error
#undef error_v


void gs1_freeSyntaxDictionaryEntries(const gs1_encoder* const ctx, struct aiEntry *sd) {

	(void)ctx;

	assert(sd);

	while (*sd->aiFirst) {
		*sd->aiFirst = '\0';
		freeEntryStrings(sd);
		sd++;
	}

}


#ifdef UNIT_TESTS

#define TEST_NO_MAIN
#include "acutest.h"
#include "unittest.h"

static void test_parseSyntaxDictionaryEntry(gs1_encoder* const ctx, char* const sdEntry, const struct aiEntry expectedAIentries[], const gs1_encoder_err_t expect_err) {

	const bool expectSuccess = expect_err == gs1_encoder_eNO_ERROR;

	struct testTable {
		struct aiEntry entries[12];
		struct specSlot specs[12];
	};
	int16_t numOut, expectOut = 0;
	size_t i, j, k;
	char buf[256] = {0};
	struct testTable *table;
	struct aiEntry *out, *tmp;

	TEST_CASE(sdEntry);

	table = GS1_ENCODERS_CALLOC(1, sizeof(struct testTable));
	if (!table) {
		// LCOV_EXCL_START: test-harness defence — only fires if calloc itself fails inside the helper
		TEST_ASSERT(table != NULL);
		return;
		// LCOV_EXCL_STOP
	}
	out = table->entries;

	*out->aiFirst = '\0';
	tmp = out;
	strcpy(buf, sdEntry);

	ctx->err = gs1_encoder_eNO_ERROR;
	numOut = (int16_t)parseSyntaxDictionaryEntry(ctx, buf, out, table->specs, &tmp);

	if (!expectSuccess) {
		TEST_CHECK(numOut == -1);
		TEST_MSG("Expacted failure. Got %d aiEntries", numOut);
		TEST_CHECK(ctx->err == expect_err);
		TEST_MSG("Expected err: %d; Got err: %d (%s)", expect_err, ctx->err, ctx->errMsg);
		goto out;
	}

	TEST_CHECK(numOut >= 0);
	TEST_MSG("Expected success. Got error: %s", ctx->errMsg);
	if (numOut == -1)
		goto out;  // LCOV_EXCL_LINE: defensive flow after TEST_CHECK (which reports without aborting); only fires if a test fixture mis-marks expectSuccess

	while (*expectedAIentries[expectOut].aiFirst)
		expectOut++;

	TEST_CHECK(numOut == expectOut);
	TEST_MSG("Got %d aiEntries; Expected %d", numOut, expectOut);

	/*
	 * Compare the aiEntries received from the parsed output with the expect
	 * output
	 *
	 */
	for (i = 0; i < (size_t)expectOut && i < (size_t)numOut; i++) {
		TEST_CHECK(out[i].ailen == expectedAIentries[i].ailen && memcmp(out[i].aiFirst, expectedAIentries[i].aiFirst, out[i].ailen) == 0);
		TEST_CHECK(out[i].aiLastDigit == expectedAIentries[i].aiLastDigit);
		TEST_CHECK(out[i].fnc1 == expectedAIentries[i].fnc1);
		TEST_CHECK(out[i].dlDataAttr == expectedAIentries[i].dlDataAttr);
		assert(out[i].spec && expectedAIentries[i].spec);	// Set for every parsed and expected entry
		for (j = 0; j < MAX_SPEC_COMPONENTS; j++) {
			TEST_CHECK(out[i].spec[j].cset == expectedAIentries[i].spec[j].cset);
			TEST_CHECK(out[i].spec[j].min  == expectedAIentries[i].spec[j].min );
			TEST_CHECK(out[i].spec[j].max  == expectedAIentries[i].spec[j].max );
			for (k = 0; k < MAX_LINTERS; k++)
				TEST_CHECK(out[i].spec[j].linters[k] == expectedAIentries[i].spec[j].linters[k]);
		}
		TEST_CHECK(strcmp(out[i].attrs, expectedAIentries[i].attrs) == 0);
		TEST_CHECK(strcmp(out[i].title, expectedAIentries[i].title) == 0);
	}

out:
	gs1_freeSyntaxDictionaryEntries(ctx, out);
	GS1_ENCODERS_FREE(table);

}


struct test_parse_sd_entry_s {
	gs1_encoder_err_t err;
	char* sdEntry;
	struct aiEntry aiEntries[11];
};

#define E(x) gs1_encoder_e##x
struct test_parse_sd_entry_s tests_parse_sd_entry[] = {

	/*
	 *  Empty lines and comments
	 *
	 */
	{ E(OK),  "",				{ AI_ENTRY_TERMINATOR } },
	{ E(OK),  "#",				{ AI_ENTRY_TERMINATOR } },
	{ E(OK),  "# ",				{ AI_ENTRY_TERMINATOR } },
	{ E(OK),  "# COMMENT",			{ AI_ENTRY_TERMINATOR } },

	/*
	 *  AI: single AI, various widths
	 *
	 */
	{ E(OK), "90  ?  X..30  # INTERNAL", {						/* Single AI */
		AI_ENTRY_SPEC("90", '0', DO_FNC1, DL_DATA_ATTR, X,1,30,MAN,_,_,_, __, __, __, __, "", "INTERNAL"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(OK), "253  ?  N13,csum,gcppos1 [X..17]  dlpkey  # GDTI", {			/* 3-digit AI, optional component */
		AI_ENTRY_SPEC("253", '3', DO_FNC1, DL_DATA_ATTR, N,13,13,MAN,csum,gcppos1,_, X,1,17,OPT,_,_,_, __, __, __, "dlpkey", "GDTI"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(OK), "8200  X..70  req=01  # PRODUCT URL", {			/* 4-digit AI, not GS1 DL URI data attr */
		AI_ENTRY_SPEC("8200", '0', DO_FNC1, NO_DATA_ATTR, X,1,70,MAN,_,_,_, __, __, __, __, "req=01", "PRODUCT URL"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(AI_HAS_WRONG_WIDTH), "9  X1", {						/* AI too short */
		AI_ENTRY_TERMINATOR
	} },
	{ E(AI_HAS_WRONG_WIDTH), "12345  X1", {						/* AI too long */
		AI_ENTRY_TERMINATOR
	} },
	{ E(AI_MUST_BE_NUMERIC), "9a  X1", {						/* AI not numeric */
		AI_ENTRY_TERMINATOR
	} },

	/*
	 *  AI: range of AIs
	 *
	 */
	{ E(OK), "91-99  ?  X..90  # INTERNAL", {					/* Range of AIs */
		AI_ENTRY_SPEC("91", '9', DO_FNC1, DL_DATA_ATTR, X,1,90,MAN,_,_,_, __, __, __, __, "", "INTERNAL"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(AI_RANGE_HAS_WRONG_WIDTH), "9-99  X1", {					/* Range: wrong width */
		AI_ENTRY_TERMINATOR
	} },
	{ E(AIS_IN_RANGE_MUST_HAVE_EQUAL_WIDTH), "9-099  X1", {				/* Range: unequal width */
		AI_ENTRY_TERMINATOR
	} },
	{ E(AIS_MUST_BE_NUMERIC), "9a-99  X1", {					/* Range: non-numeric */
		AI_ENTRY_TERMINATOR
	} },
	{ E(AI_RANGE_PARTS_MAY_ONLY_DIFFER_IN_LAST_DIGIT), "10-29  X1", {		/* Range: differ in more than last digit */
		AI_ENTRY_TERMINATOR
	} },
	{ E(AI_RANGE_END_MUST_EXCEED_RANGE_START), "95-91  X1", {			/* Range: end does not exceed start */
		AI_ENTRY_TERMINATOR
	} },

	/*
	 *  Flags: *, !, ?
	 *
	 */
	{ E(OK), "01  * ?  N14,csum,gcppos1  ex=02,255,37  dlpkey=22,10,21|235  # GTIN", {	/* FNC1 not required, gappy flags */
		AI_ENTRY_SPEC("01", '1', NO_FNC1, DL_DATA_ATTR, N,14,14,MAN,csum,gcppos1,_, __, __, __, __, "ex=02,255,37 dlpkey=22,10,21|235", "GTIN"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(OK), "414  *!?  N13,csum,gcppos1  dlpkey=254|7040  # LOC No.", {		/* Christmas tree case for flags */
		AI_ENTRY_SPEC("414", '4', NO_FNC1, DL_DATA_ATTR, N,13,13,MAN,csum,gcppos1,_, __, __, __, __, "dlpkey=254|7040", "LOC No."),
	} },
	{ E(TRUNCATED_AFTER_AI), "90", {						/* Truncated after AI */
		AI_ENTRY_TERMINATOR
	} },
	{ E(TRUNCATED_AFTER_FLAGS), "90  ?", {						/* Truncated after flags */
		AI_ENTRY_TERMINATOR
	} },

	/*
	 *  Components: character sets (X, N, Y, Z)
	 *
	 */
	{ E(OK), "8010  ?  Y..30,gcppos1  dlpkey=8011  # CPID", {			/* CSET 32 */
		AI_ENTRY_SPEC("8010", '0', DO_FNC1, DL_DATA_ATTR, Y,1,30,MAN,gcppos1,_,_, __, __, __, __, "dlpkey=8011", "CPID"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(OK), "4307  ?  Z2,iso3166alpha2  # COUNTRY - INITIAL PROCESS.", {		/* CSET Z */
		AI_ENTRY_SPEC("4307", '7', DO_FNC1, DL_DATA_ATTR, Z,2,2,MAN,iso3166alpha2,_,_, __, __, __, __, "", "COUNTRY - INITIAL PROCESS."),
		AI_ENTRY_TERMINATOR
	} },
	{ E(UNKNOWN_CHARACTER_SET), "90  Q5", {						/* Unknown character set */
		AI_ENTRY_TERMINATOR
	} },
	{ E(UNKNOWN_CHARACTER_SET), "90  X5 [_5]", {					/* Filler is not a character set */
		AI_ENTRY_TERMINATOR
	} },
	{ E(UNKNOWN_CHARACTER_SET), "90  [_0]", {					/* Filler is not a character set */
		AI_ENTRY_TERMINATOR
	} },

	/*
	 *  Components: fixed-length format spec
	 *
	 */
	{ E(FORMAT_SPEC_TOO_SHORT), "90  X", {						/* Format spec too short */
		AI_ENTRY_TERMINATOR
	} },
	{ E(UNRECOGNISED_FORMAT_SPECIFICATION), "90  X0", {				/* Unrecognised format spec */
		AI_ENTRY_TERMINATOR
	} },
	{ E(AI_LENGTH_TOO_LONG), "90  X123", {						/* Fixed-length: too many digits */
		AI_ENTRY_TERMINATOR
	} },
	{ E(AI_LENGTH_IS_NOT_A_NUMBER), "90  X1a", {					/* Fixed-length: non-digit in length */
		AI_ENTRY_TERMINATOR
	} },

	/*
	 *  Components: variable-length format spec
	 *
	 */
	{ E(AI_LENGTH_TOO_LONG), "90  X..123", {					/* Variable-length: too many digits */
		AI_ENTRY_TERMINATOR
	} },
	{ E(AI_LENGTH_IS_NOT_A_NUMBER), "90  X..1a", {					/* Variable-length: non-digit in max */
		AI_ENTRY_TERMINATOR
	} },

	/*
	 *  Components: optional components
	 *
	 */
	{ E(OK), "7007  ?  N6,yymmdd [N..6],yymmdd  req=01,02  # HARVEST DATE", {	/* Requisites */
		AI_ENTRY_SPEC("7007", '7', DO_FNC1, DL_DATA_ATTR, N,6,6,MAN,yymmdd,_,_, N,1,6,MAN,yymmdd,_,_, __, __, __, "req=01,02", "HARVEST DATE"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(FORMAT_SPEC_FOR_OPT_COMPONENT_MISSING_RT_SQ_BRACKET), "90  [N5", {		/* Optional missing closing bracket */
		AI_ENTRY_TERMINATOR
	} },
	{ E(MANDATORY_COMPONENT_CANNOT_FOLLOW_OPTIONAL_COMPONENTS), "90  ?  [N5] X5", {	/* Mandatory component follows optional */
		AI_ENTRY_TERMINATOR
	} },

	/*
	 *  Components: count and ordering
	 *
	 */
	{ E(OK), "8001  ?  N4,nonzero N5,nonzero N3,nonzero N1,winding N1  req=01  # DIMENSIONS", {	/* Max components */
		AI_ENTRY_SPEC("8001", '1', DO_FNC1, DL_DATA_ATTR, N,4,4,MAN,nonzero,_,_, N,5,5,MAN,nonzero,_,_, N,3,3,MAN,nonzero,_,_, N,1,1,MAN,winding,_,_, N,1,1,MAN,_,_,_, "req=01", "DIMENSIONS"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(AI_IS_MISSING_COMPONENTS), "90  #", {					/* No components */
		AI_ENTRY_TERMINATOR
	} },
	{ E(NUMBER_OF_AI_COMPONENTS_EXCEEDS_IMPL), "90  ?  N1 N1 N1 N1 N1 N1", {	/* Too many components (6 > max 5) */
		AI_ENTRY_TERMINATOR
	} },
	{ E(ONLY_FINAL_COMPONENT_MAY_HAVE_VARIABLE_LENGTH), "90  ?  N..5 X..30", {	/* Non-final, variable-length component */
		AI_ENTRY_TERMINATOR
	} },
	{ E(OK), "90  X..90  # AT VALUE LIMIT", {						/* Value length at impl limit */
		AI_ENTRY_SPEC("90", '0', DO_FNC1, NO_DATA_ATTR, X,1,90,MAN,_,_,_, __, __, __, __, "", "AT VALUE LIMIT"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(AI_VALUE_LENGTH_EXCEEDS_IMPL), "90  X91", {					/* Value length exceeds impl limit */
		AI_ENTRY_TERMINATOR
	} },
	{ E(AI_VALUE_LENGTH_EXCEEDS_IMPL), "90  X99 X99 X99 X99 X99", {			/* Value length (5x99) exceeds impl limit */
		AI_ENTRY_TERMINATOR
	} },
	{ E(AI_TITLE_TOO_LONG), "90  X..90  # TTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTT", {	/* Title (73) exceeds impl limit */
		AI_ENTRY_TERMINATOR
	} },

	/*
	 *  Components: linters
	 *
	 */
	{ E(OK), "8014  X..25,csumalpha,gcppos1,hasnondigit  req=01  # MUDI", {		/* Max linters */
		AI_ENTRY_SPEC("8014", '4', DO_FNC1, NO_DATA_ATTR, X,1,25,MAN,csumalpha,gcppos1,hasnondigit, __, __, __, __, "req=01", "MUDI"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(OK), "4308  ?  N3,iso3166 N3,iso4217 N1,iso5218  # COUNTRY/CURRENCY", {
		AI_ENTRY_SPEC("4308", '8', DO_FNC1, DL_DATA_ATTR, N,3,3,MAN,iso3166,_,_, N,3,3,MAN,iso4217,_,_, N,1,1,MAN,iso5218,_,_, __, __, "", "COUNTRY/CURRENCY"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(OK), "4309  ?  N3,iso3166999 X..34,iban  # EXTENDED COUNTRY", {
		AI_ENTRY_SPEC("4309", '9', DO_FNC1, DL_DATA_ATTR, N,3,3,MAN,iso3166999,_,_, X,1,34,MAN,iban,_,_, __, __, __, "", "EXTENDED COUNTRY"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(OK), "7003  ?  N8,yyyymmdd N2,hh N2,mi [N2],ss  # EXPIRATION DATE/TIME", {
		AI_ENTRY_SPEC("7003", '3', DO_FNC1, DL_DATA_ATTR, N,8,8,MAN,yyyymmdd,_,_, N,2,2,MAN,hh,_,_, N,2,2,MAN,mi,_,_, N,2,2,OPT,ss,_,_, __, "", "EXPIRATION DATE/TIME"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(OK), "7006  ?  N6,yymmd0 [N8],yyyymmd0  # FIRST FREEZE DATE", {
		AI_ENTRY_SPEC("7006", '6', DO_FNC1, DL_DATA_ATTR, N,6,6,MAN,yymmd0,_,_, N,8,8,OPT,yyyymmd0,_,_, __, __, __, "", "FIRST FREEZE DATE"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(OK), "4310  ?  N4,hhmi N10,latitude N11,longitude  # GEO/TIME", {
		AI_ENTRY_SPEC("4310", '0', DO_FNC1, DL_DATA_ATTR, N,4,4,MAN,hhmi,_,_, N,10,10,MAN,latitude,_,_, N,11,11,MAN,longitude,_,_, __, __, "", "GEO/TIME"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(OK), "4320  ?  X20,cset82,cset39,cset64  # CSET TEST", {
		AI_ENTRY_SPEC("4320", '0', DO_FNC1, DL_DATA_ATTR, X,20,20,MAN,cset82,cset39,cset64, __, __, __, __, "", "CSET TEST"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(OK), "4321  ?  N10,csetnumeric X..10,hyphen  # CSET TEST 2", {
		AI_ENTRY_SPEC("4321", '1', DO_FNC1, DL_DATA_ATTR, N,10,10,MAN,csetnumeric,_,_, X,1,10,MAN,hyphen,_,_, __, __, __, "", "CSET TEST 2"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(OK), "4322  ?  N1,yesno N1,zero [N..5],nozeroprefix  # FLAGS", {
		AI_ENTRY_SPEC("4322", '2', DO_FNC1, DL_DATA_ATTR, N,1,1,MAN,yesno,_,_, N,1,1,MAN,zero,_,_, N,1,5,OPT,nozeroprefix,_,_, __, __, "", "FLAGS"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(OK), "8112  ?  X..70,couponposoffer  # PAPERLESS COUPON", {
		AI_ENTRY_SPEC("8112", '2', DO_FNC1, DL_DATA_ATTR, X,1,70,MAN,couponposoffer,_,_, __, __, __, __, "", "PAPERLESS COUPON"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(OK), "4323  ?  X4,pieceoftotal [X..10],posinseqslash  # PIECE", {
		AI_ENTRY_SPEC("4323", '3', DO_FNC1, DL_DATA_ATTR, X,4,4,MAN,pieceoftotal,_,_, X,1,10,OPT,posinseqslash,_,_, __, __, __, "", "PIECE"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(OK), "4324  ?  X..70,pcenc  # ENCODED DATA", {
		AI_ENTRY_SPEC("4324", '4', DO_FNC1, DL_DATA_ATTR, X,1,70,MAN,pcenc,_,_, __, __, __, __, "", "ENCODED DATA"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(OK), "4325  ?  X..3,packagetype  # PACKAGE TYPE", {
		AI_ENTRY_SPEC("4325", '5', DO_FNC1, DL_DATA_ATTR, X,1,3,MAN,packagetype,_,_, __, __, __, __, "", "PACKAGE TYPE"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(OK), "4326  ?  X3,importeridx [X..70],mediatype  # IMPORT MEDIA", {
		AI_ENTRY_SPEC("4326", '6', DO_FNC1, DL_DATA_ATTR, X,3,3,MAN,importeridx,_,_, X,1,70,OPT,mediatype,_,_, __, __, __, "", "IMPORT MEDIA"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(OK), "4329  ?  X20,gcppos2 [N..2],ss  # CODE", {
		AI_ENTRY_SPEC("4329", '9', DO_FNC1, DL_DATA_ATTR, X,20,20,MAN,gcppos2,_,_, N,1,2,OPT,ss,_,_, __, __, __, "", "CODE"),
		AI_ENTRY_TERMINATOR
	} },
	{ E(NUMBER_OF_LINTERS_EXCEEDS_IMPL_LIMIT), "90  X5,csum,csum,csum,csum", {	/* Too many linters (4 > max 3) */
		AI_ENTRY_TERMINATOR
	} },
	{ E(UNKNOWN_LINTER), "90  X5,badlinter", {					/* Unknown linter */
		AI_ENTRY_TERMINATOR
	} },

	/*
	 *  Attributes
	 *
	 */
	{ E(OK), "90  ?  X..30  req=999", {						/* Attrs and no title */
		AI_ENTRY_SPEC("90", '0', DO_FNC1, DL_DATA_ATTR, X,1,30,MAN,_,_,_, __, __, __, __, "req=999", ""),
		AI_ENTRY_TERMINATOR
	} },
	{ E(ATTRIBUTE_NAME_REQUIRED_ON_LHS_OF_ASSIGNMENT), "90  X5  =value", {		/* Missing attribute name (LHS) */
		AI_ENTRY_TERMINATOR
	} },
	{ E(UNKNOWN_CHARACTER_SET), "90  X5  Req=01", {					/* Attribute name: illegal chars (caught as bad component) */
		AI_ENTRY_TERMINATOR
	} },
	{ E(ATTRIBUTE_NAME_CONTAINS_ILLEGAL_CHARACTERS), "90  X5  req1=01", {		/* Attribute name: illegal chars (digit in name) */
		AI_ENTRY_TERMINATOR
	} },
	{ E(ATTRIBUTE_VALUE_CONTAINS_ILLEGAL_CHARACTERS), "90  X5  req=!!", {		/* Attribute value: illegal chars */
		AI_ENTRY_TERMINATOR
	} },
	{ E(ATTRIBUTE_VALUE_REQUIRED_ON_RHS_OF_ASSIGNMENT), "90  X5  req=", {		/* Missing attribute value (RHS) */
		AI_ENTRY_TERMINATOR
	} },
	{ E(UNKNOWN_CHARACTER_SET), "90  X5  Req", {					/* Singleton name: illegal chars (caught as bad component) */
		AI_ENTRY_TERMINATOR
	} },
	{ E(SINGLETON_ATTRIBUTE_NAME_CONTAINS_ILLEGAL_CHARACTERS), "90  X5  req1", {	/* Singleton name: illegal chars (digit in name) */
		AI_ENTRY_TERMINATOR
	} },

	/*
	 *  Title
	 *
	 */
	{ E(OK), "8110  ?  X..70,couponcode", {						/* No attrs and no title */
		AI_ENTRY_SPEC("8110", '0', DO_FNC1, DL_DATA_ATTR, X,1,70,MAN,couponcode,_,_, __, __, __, __, "", ""),
		AI_ENTRY_TERMINATOR
	} },
	{ E(TITLE_CONTAINS_ILLEGAL_CHARACTERS), "90  X5  # @title", {			/* Title: illegal characters */
		AI_ENTRY_TERMINATOR
	} },

	/*
	 *  Attributes too long: cumulative attributes exceed MAX_AI_ATTR_LEN + 2 buffer
	 *
	 */
	{ E(ATTRIBUTES_TOO_LONG), "90  X5  req=01 req=02 req=03 req=04 req=05 req=06 req=07 req=08 req=09 req=10", {
		AI_ENTRY_TERMINATOR
	} },

	/*
	 *  Attribute AI references must be well-formed AIs (templates permitted)
	 *
	 */
	{ E(ATTRIBUTE_AI_IS_NOT_WELL_FORMED), "01  N14,csum  ex=0",          { AI_ENTRY_TERMINATOR } },	// AI too short
	{ E(ATTRIBUTE_AI_IS_NOT_WELL_FORMED), "01  N14,csum  req=0",         { AI_ENTRY_TERMINATOR } },	// AI too short
	{ E(ATTRIBUTE_AI_IS_NOT_WELL_FORMED), "01  N14,csum  dlpkey=1",      { AI_ENTRY_TERMINATOR } },	// AI too short
	{ E(ATTRIBUTE_AI_IS_NOT_WELL_FORMED), "01  N14,csum  ex=12345",      { AI_ENTRY_TERMINATOR } },	// AI too long
	{ E(ATTRIBUTE_AI_IS_NOT_WELL_FORMED), "01  N14,csum  dlpkey=10,,21", { AI_ENTRY_TERMINATOR } },	// Empty AI
	{ E(OK),  "3900  ?  N4  ex=39nn", {					// Template permitted
		AI_ENTRY_SPEC("3900", '0', DO_FNC1, DL_DATA_ATTR, N,4,4,MAN,_,_,_, __, __, __, __, "ex=39nn", ""),
		AI_ENTRY_TERMINATOR
	} },

	/*
	 *  '*' (NO_FNC1) requires a predefined length: all components fixed and
	 *  mandatory, unless the AI's length is computed by a formula (e.g. AI 23)
	 *
	 */
	{ E(NO_FNC1_AI_MUST_BE_PREDEFINED_LENGTH), "90  *  X..30",          { AI_ENTRY_TERMINATOR } },	// Variable final
	{ E(NO_FNC1_AI_MUST_BE_PREDEFINED_LENGTH), "90  *  X5  X..30",      { AI_ENTRY_TERMINATOR } },	// Variable final
	{ E(NO_FNC1_AI_MUST_BE_PREDEFINED_LENGTH), "90  *  [X5]",           { AI_ENTRY_TERMINATOR } },	// Optional
	{ E(OK),  "90  *  X5", {						// Fixed + mandatory: OK
		AI_ENTRY_SPEC("90", '0', NO_FNC1, NO_DATA_ATTR, X,5,5,MAN,_,_,_, __, __, __, __, "", ""),
		AI_ENTRY_TERMINATOR
	} },
	{ E(OK),  "23  *  N..20", {						// Formula AI exempt
		AI_ENTRY_SPEC("23", '3', NO_FNC1, NO_DATA_ATTR, N,1,20,MAN,_,_,_, __, __, __, __, "", ""),
		AI_ENTRY_TERMINATOR
	} },

	/*
	 *  Entry too long: exceeds MAX_SD_ENTRY_LEN (150)
	 *
	 */
	{ E(ENTRY_TOO_LONG), "90  X5  # title_padding_aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", {
		AI_ENTRY_TERMINATOR
	} },
};
#undef E

void test_syn_parseSyntaxDictionaryEntry(void) {

	size_t i;

	gs1_encoder* ctx;
	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

	for (i = 0; i < SIZEOF_ARRAY(tests_parse_sd_entry); i++)
		test_parseSyntaxDictionaryEntry(ctx, tests_parse_sd_entry[i].sdEntry, tests_parse_sd_entry[i].aiEntries, tests_parse_sd_entry[i].err);

	gs1_encoder_free(ctx);

}


// Exhaustive d/n placement check for attribute AI references at lengths 2, 3
// and 4: 1+ leading digits optionally followed by trailing 'n' wildcards
void test_syn_attrTemplateForm(void) {

	static const struct { const char* pat; bool valid; } cases[] = {
		// Length 2 (4 placements; valid: dd, dn)
		{ "01",   true  }, { "0n",   true  }, { "n0",   false }, { "nn",   false },
		// Length 3 (8 placements; valid: ddd, ddn, dnn)
		{ "012",  true  }, { "01n",  true  }, { "0n2",  false }, { "0nn",  true  },
		{ "n01",  false }, { "n0n",  false }, { "nn0",  false }, { "nnn",  false },
		// Length 4 (16 placements; valid: dddd, dddn, ddnn, dnnn)
		{ "0123", true  }, { "012n", true  }, { "01n3", false }, { "01nn", true  },
		{ "0n23", false }, { "0n2n", false }, { "0nn3", false }, { "0nnn", true  },
		{ "n012", false }, { "n01n", false }, { "n0n2", false }, { "n0nn", false },
		{ "nn01", false }, { "nn0n", false }, { "nnn0", false }, { "nnnn", false },
	};
	gs1_encoder* ctx;
	struct aiEntry sd[2];
	struct specSlot specs[2];
	char buf[64];
	size_t i;

	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

	for (i = 0; i < SIZEOF_ARRAY(cases); i++) {
		int numOut;
		struct aiEntry *pos = sd;
		snprintf(buf, sizeof(buf), "01  N14,csum  ex=%s", cases[i].pat);
		numOut = parseSyntaxDictionaryEntry(ctx, buf, sd, specs, &pos);
		TEST_CHECK((numOut > 0) == cases[i].valid);
		TEST_MSG("pattern '%s' expected valid=%d got numOut=%d (err: %s)",
			 cases[i].pat, cases[i].valid, numOut, ctx->errMsg);
		if (numOut > 0)
			gs1_freeSyntaxDictionaryEntries(ctx, sd);
	}

	gs1_encoder_free(ctx);

}


void test_syn_allocFailures(void) {

	const char* const path = "test-syndict-alloc.txt";
	gs1_encoder* ctx;
	FILE *fp;

	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

	fp = fopen(path, "w");
	TEST_ASSERT(fp != NULL);
	if (!fp) { gs1_encoder_free(ctx); return; }
	fputs("01  N14,csum  # GTIN\n", fp);
	fclose(fp);

	/*
	 *  gs1_loadSyntaxDictionary: malloc failure for AI table
	 *
	 */
	test_alloc_fail_at = 1;
	TEST_CHECK(gs1_loadSyntaxDictionary(ctx, path) == NULL);
	TEST_CHECK(ctx->err == gs1_encoder_eFAILED_TO_ALLOCATE_AI_TABLE);
	test_alloc_fail_at = 0;

	/*
	 *  Each allocation of a load that grows the entries and the specs fails cleanly
	 *
	 */
	fp = fopen(path, "w");
	TEST_ASSERT(fp != NULL);
	if (!fp) { gs1_encoder_free(ctx); return; }
	fputs("01  N14,csum  # GTIN\n02  N14,csum  # CONTENT\n10  X..20  # BATCH/LOT\n11  N6,yymmd0  # PROD DATE\n"
	      "21  X..20  # SERIAL\n22  X..20  # CPV\n", fp);
	fclose(fp);
	{
		struct aiEntry *sd;
		int i;
		for (i = 1; ; i++) {
			TEST_CASE_("Allocation %d", i);
			test_alloc_fail_at = i;
			sd = gs1_loadSyntaxDictionary(ctx, path);
			test_alloc_fail_at = 0;
			if (sd)
				break;
			TEST_CHECK(ctx->err == gs1_encoder_eFAILED_TO_ALLOCATE_AI_TABLE ||
				   ((ctx->err == gs1_encoder_eFAILED_TO_ALLOCATE_MEMORY_FOR_ATTRS || ctx->err == gs1_encoder_eFAILED_TO_ALLOCATE_MEMORY_FOR_TITLE) &&
				    strncmp(ctx->errMsg, "Syntax Dictionary line ", 23) == 0));
			TEST_MSG("Got err: %d (%s)", ctx->err, ctx->errMsg);
		}
		TEST_CHECK(i > 15);				// Entries, specs, 12 strings, growth and the final resize
		gs1_freeSyntaxDictionaryEntries(ctx, sd);
		GS1_ENCODERS_FREE(sd);
	}

	remove(path);
	gs1_encoder_free(ctx);

}


void test_syn_loadGrowth(void) {

	const char* const path = "test-syndict-growth.txt";
	gs1_encoder* ctx;
	struct aiEntry *sd;
	FILE *fp;
	int ai;

	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

	// Many more entries and specs than the initial capacities, with no two consecutive entries sharing a spec
	fp = fopen(path, "w");
	TEST_ASSERT(fp != NULL);
	if (!fp) { gs1_encoder_free(ctx); return; }
	for (ai = 100; ai < 900; ai++)
		fprintf(fp, "%d  %s  # T%d\n", ai, ai % 2 ? "N1" : "X..9", ai);
	fclose(fp);

	sd = gs1_loadSyntaxDictionary(ctx, path);
	TEST_ASSERT(sd != NULL);
	if (!sd) { remove(path); gs1_encoder_free(ctx); return; }
	for (ai = 100; ai < 900; ai++) {
		const struct aiEntry* const e = &sd[ai - 100];
		char expect[8];
		TEST_CASE_("AI %d", ai);
		snprintf(expect, sizeof(expect), "T%d", ai);
		TEST_CHECK(e->ailen == 3 && memcmp(e->aiFirst, expect + 1, 3) == 0 && e->aiLastDigit == expect[3]);
		TEST_CHECK(strcmp(e->title, expect) == 0);
		TEST_CHECK(e->spec[0].cset == (ai % 2 ? cset_N : cset_X) && e->spec[0].max == (ai % 2 ? 1 : 9));
		TEST_CHECK(e->spec[1].cset == cset_none);
		TEST_CHECK(e->spec == sd[0].spec + (ai - 100) * MAX_SPEC_COMPONENTS);	// The specs follow the entries in order
	}
	TEST_CASE_("Terminator");
	TEST_CHECK(*sd[800].aiFirst == '\0');
	TEST_CHECK((const void*)sd[0].spec >= (const void*)&sd[801]);
	gs1_freeSyntaxDictionaryEntries(ctx, sd);
	GS1_ENCODERS_FREE(sd);

	remove(path);
	gs1_encoder_free(ctx);

}


void test_syn_sharedSpecs(void) {

	static const struct {
		const char *line;
		int spec;
	} lines[] = {
		{ "01  N14,csum  # A",       0 },
		{ "02  N14,csum  # B",       0 },	// Same as previous
		{ "03  N14  # C",            1 },	// Linter differs
		{ "04  N13  # D",            2 },	// Length differs
		{ "05  X13  # E",            3 },	// Character set differs
		{ "06  X..13  # F",          4 },	// Minimum length differs
		{ "07  X13 X2  # G",         5 },	// Number of components differs
		{ "08  X13 [X2]  # H",       6 },	// Optionality differs
		{ "09  X13 [X2]  # I",       6 },
	};
	gs1_encoder* ctx;
	char buf[64];
	struct aiEntry out[10];
	struct specSlot specs[10];
	struct aiEntry *pos;
	size_t i;

	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

	memset(out, 0, sizeof(out));
	pos = out;
	for (i = 0; i < SIZEOF_ARRAY(lines); i++) {
		TEST_CASE(lines[i].line);
		strcpy(buf, lines[i].line);
		TEST_CHECK(parseSyntaxDictionaryEntry(ctx, buf, out, specs, &pos) == (int)i + 1);
		TEST_CHECK(out[i].spec == specs[lines[i].spec].comps);
	}
	gs1_freeSyntaxDictionaryEntries(ctx, out);

	gs1_encoder_free(ctx);

}


void test_syn_strdupFailures(void) {

	gs1_encoder* ctx;
	char buf[256];
	struct aiEntry out[10];
	struct specSlot specs[10];
	struct aiEntry *pos;

	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

	// No-title entry, fail at title strdup: attrs(1), title(2)
	memset(out, 0, sizeof(out));
	pos = out;
	strcpy(buf, "90  X..30");
	test_alloc_fail_at = 2;
	TEST_CHECK(parseSyntaxDictionaryEntry(ctx, buf, out, specs, &pos) == -1);
	TEST_CHECK(ctx->err == gs1_encoder_eFAILED_TO_ALLOCATE_MEMORY_FOR_TITLE);
	test_alloc_fail_at = 0;
	gs1_freeSyntaxDictionaryEntries(ctx, out);

	// Range entry, fail at attrs strdup: attrs(1)
	memset(out, 0, sizeof(out));
	pos = out;
	strcpy(buf, "91-99  X..30  # TITLE");
	test_alloc_fail_at = 1;
	TEST_CHECK(parseSyntaxDictionaryEntry(ctx, buf, out, specs, &pos) == -1);
	TEST_CHECK(ctx->err == gs1_encoder_eFAILED_TO_ALLOCATE_MEMORY_FOR_ATTRS);
	test_alloc_fail_at = 0;
	gs1_freeSyntaxDictionaryEntries(ctx, out);

	// Range entry, fail at title strdup: attrs(1), title(2)
	memset(out, 0, sizeof(out));
	pos = out;
	strcpy(buf, "91-99  X..30  # TITLE");
	test_alloc_fail_at = 2;
	TEST_CHECK(parseSyntaxDictionaryEntry(ctx, buf, out, specs, &pos) == -1);
	TEST_CHECK(ctx->err == gs1_encoder_eFAILED_TO_ALLOCATE_MEMORY_FOR_TITLE);
	test_alloc_fail_at = 0;
	gs1_freeSyntaxDictionaryEntries(ctx, out);

	gs1_encoder_free(ctx);

}


void test_syn_lineTooLong(void) {

	const char* const path = "test-syndict-too-long.txt";
	gs1_encoder* ctx;
	FILE *fp;
	struct aiEntry *sd;
	int i;

	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

	fp = fopen(path, "w");
	TEST_ASSERT(fp != NULL);
	if (!fp) { gs1_encoder_free(ctx); return; }
	// Line overruns the fgets buffer; second line ensures !feof when fgets returns partial
	fputs("90  X..30  # ", fp);
	for (i = 0; i < MAX_SD_ENTRY_LEN + 50; i++)
		fputc('a', fp);
	fputc('\n', fp);
	fputs("91  X..30  # OK\n", fp);
	fclose(fp);

	sd = gs1_loadSyntaxDictionary(ctx, path);
	TEST_CHECK(sd == NULL);
	TEST_CHECK(ctx->err == gs1_encoder_eSYNTAX_DICTIONARY_LINE_EXCEEDS_IMPL);
	// LCOV_EXCL_START: cleanup only fires if the TEST_CHECK above fails
	if (sd) {
		gs1_freeSyntaxDictionaryEntries(ctx, sd);
		GS1_ENCODERS_FREE(sd);
	}
	// LCOV_EXCL_STOP

	remove(path);
	gs1_encoder_free(ctx);

}


void test_syn_nulLeadingLine(void) {

	const char* const path = "test-syndict-nul-line.txt";
	gs1_encoder* ctx;
	FILE *fp;
	struct aiEntry *sd;

	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

	fp = fopen(path, "wb");
	TEST_ASSERT(fp != NULL);
	if (!fp) { gs1_encoder_free(ctx); return; }
	// A line beginning with NUL makes strlen(buf)==0; must not read buf[-1]
	fputc('\0', fp);
	fputs("junk\n", fp);
	fputs("91  X..30  # OK\n", fp);
	fclose(fp);

	sd = gs1_loadSyntaxDictionary(ctx, path);
	TEST_CHECK(sd != NULL);
	if (sd) {
		gs1_freeSyntaxDictionaryEntries(ctx, sd);
		GS1_ENCODERS_FREE(sd);
	}

	remove(path);
	gs1_encoder_free(ctx);

}

void test_syn_cannotReadFile(void) {

	gs1_encoder* ctx;

	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

	TEST_CHECK(gs1_loadSyntaxDictionary(ctx, "no-such-syndict.txt") == NULL);
	TEST_CHECK(ctx->err == gs1_encoder_eCANNOT_READ_FILE);

	gs1_encoder_free(ctx);

}


void test_syn_dictionaryOrder(void) {

	const char* const path = "test-syndict-order.txt";
	gs1_encoder* ctx;
	FILE *fp;
	struct aiEntry *sd;

	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

	// Entry level: each AI must lexically exceed its predecessor
	{
		struct aiEntry out[10];
		struct specSlot specs[10];
		struct aiEntry *pos;
		char buf[32];

		memset(out, 0, sizeof(out));
		pos = out;
		strcpy(buf, "99  X..30  # A");
		TEST_CHECK(parseSyntaxDictionaryEntry(ctx, buf, out, specs, &pos) == 1);
		strcpy(buf, "01  N14,csum  # B");
		TEST_CHECK(parseSyntaxDictionaryEntry(ctx, buf, out, specs, &pos) == -1);
		TEST_CHECK(ctx->err == gs1_encoder_eAIS_MUST_BE_IN_ASCENDING_ORDER);
		gs1_freeSyntaxDictionaryEntries(ctx, out);
	}

	// AIs of differing length: an AI precedes any longer AI that it prefixes
	{
		struct aiEntry out[10];
		struct specSlot specs[10];
		struct aiEntry *pos;
		char buf[32];

		memset(out, 0, sizeof(out));
		pos = out;
		strcpy(buf, "011  N3  # A");
		TEST_CHECK(parseSyntaxDictionaryEntry(ctx, buf, out, specs, &pos) == 1);
		strcpy(buf, "01  N14  # B");
		TEST_CHECK(parseSyntaxDictionaryEntry(ctx, buf, out, specs, &pos) == -1);
		TEST_CHECK(ctx->err == gs1_encoder_eAIS_MUST_BE_IN_ASCENDING_ORDER);
		gs1_freeSyntaxDictionaryEntries(ctx, out);

		memset(out, 0, sizeof(out));
		pos = out;
		strcpy(buf, "01  N14  # A");
		TEST_CHECK(parseSyntaxDictionaryEntry(ctx, buf, out, specs, &pos) == 1);
		strcpy(buf, "011  N3  # B");
		TEST_CHECK(parseSyntaxDictionaryEntry(ctx, buf, out, specs, &pos) == 2);
		strcpy(buf, "02  N3  # C");
		TEST_CHECK(parseSyntaxDictionaryEntry(ctx, buf, out, specs, &pos) == 3);
		strcpy(buf, "0199  N3  # D");
		TEST_CHECK(parseSyntaxDictionaryEntry(ctx, buf, out, specs, &pos) == -1);
		TEST_CHECK(ctx->err == gs1_encoder_eAIS_MUST_BE_IN_ASCENDING_ORDER);
		gs1_freeSyntaxDictionaryEntries(ctx, out);
	}

	// Out-of-order AIs break the binary-search precondition and must be rejected
	fp = fopen(path, "wb");
	TEST_ASSERT(fp != NULL);
	if (!fp) { gs1_encoder_free(ctx); return; }
	fputs("99  X..30     # INTERNAL\n", fp);
	fputs("01  N14,csum  # GTIN\n", fp);
	fclose(fp);
	sd = gs1_loadSyntaxDictionary(ctx, path);
	TEST_CHECK(sd == NULL);
	TEST_CHECK(ctx->err == gs1_encoder_eSYNTAX_DICTIONARY_LINE_ERROR);
	if (sd) { gs1_freeSyntaxDictionaryEntries(ctx, sd); GS1_ENCODERS_FREE(sd); }

	// Duplicate AIs must be rejected
	fp = fopen(path, "wb");
	TEST_ASSERT(fp != NULL);
	if (!fp) { gs1_encoder_free(ctx); return; }
	fputs("01  N14,csum  # GTIN\n", fp);
	fputs("01  N14,csum  # GTIN duplicate\n", fp);
	fclose(fp);
	sd = gs1_loadSyntaxDictionary(ctx, path);
	TEST_CHECK(sd == NULL);
	TEST_CHECK(ctx->err == gs1_encoder_eSYNTAX_DICTIONARY_LINE_ERROR);
	if (sd) { gs1_freeSyntaxDictionaryEntries(ctx, sd); GS1_ENCODERS_FREE(sd); }

	// Overlapping ranges are duplicates once expanded and must be rejected
	fp = fopen(path, "wb");
	TEST_ASSERT(fp != NULL);
	if (!fp) { gs1_encoder_free(ctx); return; }
	fputs("3100-3105  N6  # NET WEIGHT\n", fp);
	fputs("3103-3108  N6  # NET WEIGHT overlap\n", fp);
	fclose(fp);
	sd = gs1_loadSyntaxDictionary(ctx, path);
	TEST_CHECK(sd == NULL);
	TEST_CHECK(ctx->err == gs1_encoder_eSYNTAX_DICTIONARY_LINE_ERROR);
	if (sd) { gs1_freeSyntaxDictionaryEntries(ctx, sd); GS1_ENCODERS_FREE(sd); }

	// An AI within a preceding range is a duplicate and must be rejected
	fp = fopen(path, "wb");
	TEST_ASSERT(fp != NULL);
	if (!fp) { gs1_encoder_free(ctx); return; }
	fputs("3100-3105  N6  # NET WEIGHT\n", fp);
	fputs("3105       N6  # NET WEIGHT duplicate\n", fp);
	fclose(fp);
	sd = gs1_loadSyntaxDictionary(ctx, path);
	TEST_CHECK(sd == NULL);
	TEST_CHECK(ctx->err == gs1_encoder_eSYNTAX_DICTIONARY_LINE_ERROR);
	if (sd) { gs1_freeSyntaxDictionaryEntries(ctx, sd); GS1_ENCODERS_FREE(sd); }

	// An AI immediately following a range must load
	fp = fopen(path, "wb");
	TEST_ASSERT(fp != NULL);
	if (!fp) { gs1_encoder_free(ctx); return; }
	fputs("3100-3105  N6  # NET WEIGHT\n", fp);
	fputs("3106       N6  # NEXT\n", fp);
	fclose(fp);
	sd = gs1_loadSyntaxDictionary(ctx, path);
	TEST_CHECK(sd != NULL);
	if (sd) { gs1_freeSyntaxDictionaryEntries(ctx, sd); GS1_ENCODERS_FREE(sd); }

	// Strictly-ascending AIs (including a non-overlapping range) must load
	fp = fopen(path, "wb");
	TEST_ASSERT(fp != NULL);
	if (!fp) { gs1_encoder_free(ctx); return; }
	fputs("01         N14,csum  # GTIN\n", fp);
	fputs("3100-3105  N6        # NET WEIGHT\n", fp);
	fputs("99         X..30     # INTERNAL\n", fp);
	fclose(fp);
	sd = gs1_loadSyntaxDictionary(ctx, path);
	TEST_CHECK(sd != NULL);
	if (sd) { gs1_freeSyntaxDictionaryEntries(ctx, sd); GS1_ENCODERS_FREE(sd); }

	remove(path);
	gs1_encoder_free(ctx);

}

#endif  /* UNIT_TESTS */


#endif  /* EXCLUDE_SYNTAX_DICTIONARY_LOADER */
