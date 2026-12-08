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
#include <stdlib.h>					// IWYU pragma: keep
#include <stdio.h>
#include <string.h>

#include "syntax/gs1syntaxdictionary.h"
#include "gs1encoders.h"
#include "enc-private.h"
#include "debug.h"
#include "ai.h"
#include "syn.h"
#include "dl.h"
#include "tr.h"


/*
 * An embedded AI table that can be loaded when the Syntax Dictionary is not
 * available.
 *
 */
#ifndef EXCLUDE_EMBEDDED_AI_TABLE
#include "aitable.inc"
#endif  /* EXCLUDE_EMBEDDED_AI_TABLE */


/*
 *  This library stores a compact representation of AI data (FNC1 in first) in
 *  unbracketed format where "^" represents FNC1, i.e. "^..."
 *
 *  Ingested AI element strings and GS1 Digital Link URI data is parsed then
 *  processed (validated) into the aforementioned form. Either during parsing
 *  or processing a table of extracted AIs is populated consisting of a pointer
 *  to an AI table entry, as well as pointers to the start of the AI and its
 *  value, as well as their respective lengths:
 *
 *    kind        :  the kind of entry
 *    aiEntry     -> aiTable entry
 *    ai          -> Start of AI in the AI data string
 *    ailen       :  Length of AI
 *    value       -> Start of value in the AI data string
 *    vallen      :  Length of value
 *    dlPathOrder :  Denotes the position in a DL URI path component
 *
 *  This ensures that we only store a single instance of the input that has
 *  been provided by the provided by the user, whether they have provided
 *  bracketed AI data or scan data.
 *
 *  GS1 Digital Link inputs are an exception since they must be stored as
 *  given, ready to be encoded directly into a barcode symbol. Unlike
 *  conversion between bracketed/unbracketed AI data and scan data, by
 *  specification the conversion between GS1 Digital Link URIs and AI syntax is
 *  not bijective: the URI stem is lost, element order may not be preserved and
 *  AI values may be normalised into canonical form.
 *
 *  The extracted AI element string is stored in dlAIbuffer which is used as
 *  the storage for HRI text and construction bracketed AI strings.
 *
 */


/*
 *  Create a mapping of two-digit AI prefixes to AI length. All AIs that start
 *  with the same two digits shall have the same AI length.
 *
 */
static bool populateAIlengthByPrefix(gs1_encoder* const ctx) {
	const struct aiEntry *e;

	memset(ctx->aiLengthByPrefix, 0, sizeof(ctx->aiLengthByPrefix));

	for (e = ctx->aiTable; *e->aiFirst; e++) {
		const uint8_t first = (uint8_t)((e->aiFirst[0] - '0') * 10 + (e->aiFirst[1] - '0'));
		const uint8_t last = e->ailen == 2 ? (uint8_t)(first + (e->aiLastDigit - e->aiFirst[1])) : first;	// A two-digit range spans prefixes
		uint8_t prefix;
		for (prefix = first; prefix <= last; prefix++) {
			if (ctx->aiLengthByPrefix[prefix] != 0 && ctx->aiLengthByPrefix[prefix] != e->ailen) {
				SET_ERR_V(AI_TABLE_BROKEN_PREFIXES_DIFFER_IN_LENGTH, e->aiFirst[0], (char)('0' + prefix % 10));
				return false;
			}
			ctx->aiLengthByPrefix[prefix] = e->ailen;
		}
	}

	return true;
}

static inline __ATTR_PURE uint8_t aiLengthByPrefix(const gs1_encoder* const ctx, const char *ai) {
	assert(ai[0] >= '0' && ai[0] <= '9' && ai[1] >= '0' && ai[1] <= '9');
	return ctx->aiLengthByPrefix[(ai[0] - '0') * 10 + (ai[1] - '0')];
}


bool gs1_setAItable(gs1_encoder* const ctx, struct aiEntry *aiTable) {

	const struct aiEntry *e;

	/*
	 *  Clear the current AI table
	 *
	 */
	if (ctx->aiTableOwned) {
#ifndef EXCLUDE_SYNTAX_DICTIONARY_LOADER
		gs1_freeSyntaxDictionaryEntries(ctx, ctx->aiTableOwned);
#endif
		GS1_ENCODERS_FREE(ctx->aiTableOwned);
		ctx->aiTableOwned = NULL;
		ctx->aiTable = NULL;
	}

	/*
	 *  Set the given AI table and populate the various additional
	 *  structures with information extracted from the AI table.
	 *
	 */
#ifdef EXCLUDE_EMBEDDED_AI_TABLE
	assert(aiTable);		// NULL selects the embedded table
#endif
	if (aiTable) {
		ctx->aiTable = aiTable;
		ctx->aiTableOwned = aiTable;
	}
#ifndef EXCLUDE_EMBEDDED_AI_TABLE
	else
		ctx->aiTable = embedded_ai_table;
#endif

	ctx->aiTableEntries = 0;
	for (e = ctx->aiTable; *e->aiFirst; e++)
		ctx->aiTableEntries++;

	if (!populateAIlengthByPrefix(ctx))
		goto fail;

#ifndef EXCLUDE_EMBEDDED_AI_TABLE
	if (ctx->aiTable == embedded_ai_table) {	// Its DL key-qualifier list is precomputed, so needs no heap
		ctx->dlKeyQualifiers = embedded_dl_key_qualifiers;
		ctx->numDLkeyQualifiers = (int)SIZEOF_ARRAY(embedded_dl_key_qualifiers);
		return true;
	}
#endif

#ifndef EXCLUDE_SYNTAX_DICTIONARY_LOADER
	if (!gs1_populateDLkeyQualifiers(ctx))
		goto fail;
#endif

	return true;

fail:

	if (ctx->aiTableOwned) {		// Ownership was taken above, so release it
#ifndef EXCLUDE_SYNTAX_DICTIONARY_LOADER
		gs1_freeSyntaxDictionaryEntries(ctx, ctx->aiTableOwned);
#endif
		GS1_ENCODERS_FREE(ctx->aiTableOwned);
		ctx->aiTableOwned = NULL;
	}
	ctx->aiTable = NULL;
	return false;

}


/*
 *  AI prefixes that are pre-defined as fixed-length and do not require
 *  termination by an FNC1 character. Normally the AI table entry determines
 *  whether an FNC1 is required, however this list is consulted when vivifying
 *  an unknown AI since not all prefixes are currently in use.
 *
 */
#define VL 0		// Variable-length

static const uint8_t fixedAIprefixLengths[100] = {
	18, 14, 14, 14, 16,				/* (00) - (04) */
	VL, VL, VL, VL, VL, VL,
	 6,  6,  6,  6,  6,  6,  6,  6,  6,  2,		/* (11) - (20) */
	VL, VL,
	VL,						/* (23) no longer defined as fixed length, now (235) allocated as TPX */
	VL, VL, VL, VL, VL, VL, VL,
	 6,  6,  6,  6,  6,  6,				/* (31) - (36) */
	VL, VL, VL, VL,
	13,						/* (41)        */
	VL, VL, VL, VL, VL, VL, VL, VL,
	VL, VL, VL, VL, VL, VL, VL, VL, VL, VL,
	VL, VL, VL, VL, VL, VL, VL, VL, VL, VL,
	VL, VL, VL, VL, VL, VL, VL, VL, VL, VL,
	VL, VL, VL, VL, VL, VL, VL, VL, VL, VL,
	VL, VL, VL, VL, VL, VL, VL, VL, VL, VL,
};

static inline __ATTR_PURE uint8_t valLengthByPrefix(const char* const ai) {
	assert(ai[0] >= '0' && ai[0] <= '9' && ai[1] >= '0' && ai[1] <= '9');
	return fixedAIprefixLengths[(ai[0] - '0') * 10 + (ai[1] - '0')];
}


/*
 * Retired AI (23) derives pre-defined length based on leading character of value
 *
 */
static __ATTR_PURE size_t derived_length_ai23(const char* const value) {
	return (value[0] >= '0' && value[0] <= '9') ? (size_t)((value[0] - '0') * 2 + 2) : 0;
}

typedef size_t (*derived_length_t)(const char* value);

// Two-digit AI prefixes whose values have a derived length; few, so searched linearly
static const struct {
	uint8_t prefix;
	derived_length_t fn;
} aiDerivedLengths[] = {
	{ 23, derived_length_ai23 },
};

static __ATTR_PURE derived_length_t aiDerivedLengthFn(const char* const ai) {
	const uint8_t prefix = (uint8_t)((ai[0] - '0') * 10 + (ai[1] - '0'));
	size_t i;
	assert(ai[0] >= '0' && ai[0] <= '9' && ai[1] >= '0' && ai[1] <= '9');
	for (i = 0; i < SIZEOF_ARRAY(aiDerivedLengths); i++)
		if (aiDerivedLengths[i].prefix == prefix)
			return aiDerivedLengths[i].fn;
	return NULL;
}

__ATTR_PURE bool gs1_aiPrefixHasDerivedLength(const char* const ai) {
	return aiDerivedLengthFn(ai) != NULL;
}


/*
 * Pseudo AI table entries allowing AIs that are not present in the above table
 * to be "vivified" if PermitUnknownAIs is enabled
 *
 */
static const struct aiComponent spec_unknownVL[] = { COMP( X,1,MAX_AI_VALUE_LEN,MAN,_,_,_ ), SPEC_END };
static const struct aiComponent spec_unknown13[] = { COMP( X,13,13,MAN,_,_,_ ), SPEC_END };
static const struct aiComponent spec_unknown6[]  = { COMP( X,6,6,MAN,_,_,_ ), SPEC_END };

static const struct aiEntry unknownAI =
	AI_ENTRY( ""    , '\0', DO_FNC1, XX_DATA_ATTR, spec_unknownVL, "", "UNKNOWN" );
static const struct aiEntry unknownAI3 =
	AI_ENTRY( "XXX" , 'X', DO_FNC1, XX_DATA_ATTR, spec_unknownVL, "", "UNKNOWN" );
static const struct aiEntry unknownAI4 =
	AI_ENTRY( "XXXX", 'X', DO_FNC1, XX_DATA_ATTR, spec_unknownVL, "", "UNKNOWN" );
static const struct aiEntry unknownAI3fixed13 =
	AI_ENTRY( "XXX" , 'X', NO_FNC1, XX_DATA_ATTR, spec_unknown13, "", "UNKNOWN" );
static const struct aiEntry unknownAI4fixed6 =
	AI_ENTRY( "XXXX", 'X', NO_FNC1, XX_DATA_ATTR, spec_unknown6,  "", "UNKNOWN" );


/*
 *  Lookup an AI table entry matching a given AI or matching prefix of given
 *  data.
 *
 *  Providing a length will result in an exact AI lookup. Otherwise 0 length
 *  will look for an AI in the table that matches a prefix of the given data.
 *
 */
struct aiTableLookupKey {
	const char* const ai;
	size_t ailen;
};

static inline __ATTR_PURE int compareAItableAIEntryPrefix(const void* const needle, const void* const haystack, const size_t index) {
	const struct aiTableLookupKey* lookupKey = (const struct aiTableLookupKey*)needle;
	const struct aiEntry* entries = (const struct aiEntry*)haystack;
	const struct aiEntry* entry = &entries[index];

	const size_t last = (size_t)entry->ailen - 1;
	const int cmp = strncmp(entry->aiFirst, lookupKey->ai, last);	// Look for matches against the prefix of needle
	unsigned char c;

	if (cmp != 0)
		return cmp;

	c = (unsigned char)lookupKey->ai[last];			// Needle has the preceding digits, so this is at most its NUL
	if (c < (unsigned char)entry->aiFirst[last])
		return 1;
	if (c > (unsigned char)entry->aiLastDigit)
		return -1;
	return 0;							// Final digit is within the range
}

static inline __ATTR_PURE bool validateAItableAIEntryMatch(const void* const needle, const void* const haystack, const size_t index) {
	const struct aiTableLookupKey *lookupKey = (const struct aiTableLookupKey *)needle;
	const struct aiEntry *entries = (const struct aiEntry*)haystack;
	const size_t ailen = entries[index].ailen;

	return lookupKey->ailen == 0 ||			// Prefix of variable-length needle matched an entry
	       lookupKey->ailen == ailen ||		// Fixed-length needle exactly matched an entry
	       compareAItableAIEntryPrefix(needle, haystack, index) != 0;	// Fixed-length needle is not a prefix of some longer AI
}

__ATTR_PURE const struct aiEntry* gs1_lookupAIentry(const gs1_encoder* const ctx, const char *ai, size_t ailen) {

	size_t aiLenByPrefix;
	struct aiTableLookupKey lookupKey = { ai, ailen };
	ptrdiff_t index;

	assert(ailen == 0 || ailen <= strlen(ai));

	if (ailen != 0 && (ailen < MIN_AI_LEN || ailen > MAX_AI_LEN))	// Even for unknown AIs
		return NULL;

	/*
	 *  Don't attempt to find a non-digit AI
	 *
	 */
	if (!gs1_allDigits((uint8_t *)ai, ailen != 0 ? ailen : MIN_AI_LEN))
		return NULL;

	/*
	 *  With a variable-length AI lookup we might actually know the AI
	 *  length from the length by prefix table
	 *
	 */
	if (ailen == 0 && (aiLenByPrefix = aiLengthByPrefix(ctx, ai)) > 0)
		lookupKey.ailen = aiLenByPrefix;

	/*
	 *  Search AI table to find an entry that matches a prefix, with
	 *  validation for length and prefix constraints
	 *
	 */
	index = gs1_binarySearch(&lookupKey, ctx->aiTable, ctx->aiTableEntries,
				 compareAItableAIEntryPrefix, validateAItableAIEntryMatch);

	if (index >= 0)
		return &ctx->aiTable[index];	// Found and validated

	if (index == GS1_SEARCH_INVALID)
		return NULL;			// Either length mismatch or prefix conflict

	// Not found, but not conflicting with some known AI either
	assert(index == GS1_SEARCH_NOT_FOUND);

	if (!ctx->permitUnknownAIs)
		return NULL;

	/*
	 *  If permitUnknownAIs is enabled then we vivify the AI by returning a
	 *  pseudo "unknownAI" entry, but only if the length matches that
	 *  indicated by the prefix where such a length is defined.
	 *
	 *  Otherwise we return NULL ("not found") to indicate an error.
	 *
	 */
	aiLenByPrefix = aiLengthByPrefix(ctx, ai);
	if (ailen != 0 && aiLenByPrefix != 0 && aiLenByPrefix != ailen)
		return NULL;

	// Don't vivify a non-digit AI
	if (aiLenByPrefix != 0 && !gs1_allDigits((uint8_t *)ai, aiLenByPrefix))
		return NULL;

	// 2-digit AIs equal their prefix; matching needles resolve to FOUND or INVALID at bsearch, never NOT_FOUND
	assert(aiLenByPrefix != 2);

	// Return unknownAI indicator for corresponding AI length
	if (aiLenByPrefix == 3) {
		uint8_t valLenByPrefix = valLengthByPrefix(ai);
		if (valLenByPrefix == VL) return &unknownAI3;
		if (valLenByPrefix == 13) return &unknownAI3fixed13;
	} else if (aiLenByPrefix == 4) {
		uint8_t valLenByPrefix = valLengthByPrefix(ai);
		if (valLenByPrefix == VL) return &unknownAI4;
		if (valLenByPrefix ==  6) return &unknownAI4fixed6;
	}

	return &unknownAI;	// Unknown AI length

}


/*
 *  Lookup the extracted AI data using a given template, e.g. "12nn"
 *
 */
struct aiDataLookupKey {
	const char* ai;
	size_t ailen;
	size_t prefixlen;
	const char* ignoreAI;
};

static inline __ATTR_PURE int compareAIdataTemplate(const void* const needle, const void* const haystack, const size_t index) {

	const struct aiDataLookupKey* lookupKey = (const struct aiDataLookupKey*)needle;
	const struct aiValue* const* aiArray = (const struct aiValue* const*)haystack;
	const struct aiValue* const ai = aiArray[index];
	const size_t len = ai->ailen < lookupKey->prefixlen ? ai->ailen : lookupKey->prefixlen;
	int cmp;

	/*
	 *  We compare the numeric prefix only and let the validation function
	 *  take care of the rest. An AI that is shorter than the prefix and
	 *  begins it sorts first, as in compareAIPointers.
	 *
	 */
	cmp = memcmp(ai->ai, lookupKey->ai, len);
	if (cmp != 0 || len == lookupKey->prefixlen)
		return cmp;
	return -1;

}

static inline __ATTR_PURE bool validateAIdataTemplate(const void* const needle, const void* const haystack, const size_t index) {

	const struct aiDataLookupKey* lookupKey = (const struct aiDataLookupKey*)needle;
	const struct aiValue* const* aiArray = (const struct aiValue* const*)haystack;
	const struct aiValue* const ai = aiArray[index];

	/*
	 *  This is a template. The prefix already matched, but it is invalid
	 *  for the overall length not to match
	 *
	 */
	if (lookupKey->ailen != ai->ailen)
		return false;

	/*
	 *  If we are ignoring a specific AI then a match is invalid
	 *
	 */
	if (lookupKey->ignoreAI &&
	    strncmp(ai->ai, lookupKey->ignoreAI, lookupKey->ailen) == 0)
		return false;

	return true;

}


/*
 *  Compare function for sorting AI pointers by their lexical value
 *
 *  Unknown AIs of differing lengths may share a prefix, e.g. (041) and (0414),
 *  so a prefix sorts before the AIs that extend it.
 *
 */
static inline __ATTR_PURE int compareAIPointers(const void* const a, const void* const b) {

	const struct aiValue * const ai1 = *(const struct aiValue * const *)a;
	const struct aiValue * const ai2 = *(const struct aiValue * const *)b;
	const int cmp = memcmp(ai1->ai, ai2->ai, ai1->ailen < ai2->ailen ? ai1->ailen : ai2->ailen);

	if (cmp != 0)
		return cmp;
	return (ai1->ailen > ai2->ailen) - (ai1->ailen < ai2->ailen);

}


/*
 *  Search the extracted data AIs for any match with the given AI pattern,
 *  optionally returning the matched AI.
 *
 *  Ignore AI can be set to the current AI to avoid matching triggering on
 *  itself when matching by a self-referencing pattern.
 *
 */
bool gs1_existsInAIdata(const gs1_encoder* const ctx, const char* const ai, const size_t ailen, const char* const ignoreAI, struct aiValue const **matchedAI) {

	size_t prefixlen = 0;
	struct aiDataLookupKey searchKey;
	ptrdiff_t index;

	/* Count fixed digits in a template such as "35nn" (2) or "310n" (3) */
	while (prefixlen < ailen && ai[prefixlen] >= '0' && ai[prefixlen] <= '9')
		prefixlen++;

	searchKey = (struct aiDataLookupKey) { ai, ailen, prefixlen, ignoreAI };

	assert(ailen >= MIN_AI_LEN && ailen <= MAX_AI_LEN);

	if (unlikely(prefixlen < 1))
		goto fail;

	index = gs1_binarySearch(&searchKey, ctx->sortedAIs, (size_t)ctx->numSortedAIs,
				 compareAIdataTemplate, validateAIdataTemplate);

	if (unlikely(index < 0))	/* Not found or invalid */
		goto fail;

	if (matchedAI)
		*matchedAI = ctx->sortedAIs[index];

	return true;

fail:

	if (matchedAI)
		*matchedAI = NULL;
	return false;

}


/*
 *  Sort the extracted AIs to enable binary search
 *
 *  Populates the sortedAIs array with pointers to aiData entries.
 *
 */
void gs1_sortAIs(gs1_encoder* const ctx) {

	int i, j;

	assert(ctx);
	assert(ctx->numAIs <= MAX_AIS);

	if (ctx->numSortedAIs > 0)
		return;

	// Populate sortedAIs with pointers to AI data entries
	for (i = 0, j = 0; i < ctx->numAIs; i++)
		if (ctx->aiData[i].kind == aiValue_aival)
			ctx->sortedAIs[j++] = &ctx->aiData[i];

	ctx->numSortedAIs = j;

	gs1_insertionSort(ctx->sortedAIs, (size_t)ctx->numSortedAIs, sizeof(ctx->sortedAIs[0]), compareAIPointers);

}


/*
 *  Validate string between start and end pointers according to rules for an AI
 *
 */
static size_t validate_ai_val(gs1_encoder* const ctx, const char* const ai, const size_t ailen, const struct aiEntry* const entry, const char* const start, const char* const end) {

	const struct aiComponent *comp;
	const char *p = start, *r = end;

	assert(ctx);
	assert(entry);
	assert(start);
	assert(end);
	assert(end >= start);

	DEBUG_PRINT("  Considering AI (%.*s): %.*s\n", (int)ailen, ai, (int)(r-p), start);

	if (p == r) {
		SET_ERR_V(AI_DATA_IS_EMPTY, (int)ailen, ai);
		return 0;
	}

	for (comp = entry->spec; comp->cset; comp++) {

		gs1_linter_t cset_linter;
		const gs1_linter_t *l;
		size_t complen = (size_t)(r-p);		// Until given FNC1 or end...

		if (comp->max < r-p)
			complen = comp->max;		// ... reduced to max length of component

		DEBUG_PRINT("    Validating component: %.*s\n", (int)complen, p);

		if (comp->opt == OPT && complen == 0)	// Nothing to be done for an empty optional component
			continue;

		if (complen < comp->min) {
			SET_ERR_V(AI_DATA_HAS_INCORRECT_LENGTH, (int)ailen, ai);
			return 0;
		}

		/*
		 *  Run the cset linter followed by each additional linter for
		 *  the component
		 *
		 */
		switch (comp->cset) {
			case cset_N: cset_linter = gs1_lint_csetnumeric; break;
			case cset_X: cset_linter = gs1_lint_cset82; break;
			case cset_Y: cset_linter = gs1_lint_cset39; break;
			case cset_Z: cset_linter = gs1_lint_cset64; break;
			default: cset_linter = NULL; break;  // LCOV_EXCL_LINE: enum is closed; default is defensive (caught by the assert below)
		}
		assert(cset_linter);
		l = &cset_linter;
		do {

			gs1_lint_err_t err;
			size_t errpos, errlen;

			err = (*l)(p, complen, &errpos, &errlen);
			if (err) {
				char *m = ctx->linterErrMarkup;
				size_t rem = sizeof(ctx->linterErrMarkup);
				const size_t errabs = (size_t)(p-start) + errpos;	// Error offset within the whole value

				SET_ERR_V(AI_LINTER_ERROR, (int)ailen, ai, gs1_lint_err_str[err]);
				ctx->linterErr = err;

				// "(AI)before|error|after"; errpos stays component-relative for the trailing length
				m = gs1_buf_append(m, &rem, "(", 1);
				m = gs1_buf_append(m, &rem, ai, ailen);
				m = gs1_buf_append(m, &rem, ")", 1);
				m = gs1_buf_append(m, &rem, start, errabs);
				m = gs1_buf_append(m, &rem, "|", 1);
				m = gs1_buf_append(m, &rem, start + errabs, errlen);
				m = gs1_buf_append(m, &rem, "|", 1);
				m = gs1_buf_append(m, &rem, start + errabs + errlen, complen - errpos - errlen);
				*m = '\0';

				return 0;
			}
			l = (l == &cset_linter) ? &(comp->linters[0]) : l+1;

		} while (*l);

		p += complen;

	}

	return (size_t)(p-start);	// Amount of data that validation consumed

}


/*
 * Return the overall minimum and maximum lengths for an AI, by summing the components.
 *
 */
static inline __ATTR_PURE size_t aiEntryMinLength(const struct aiEntry* const entry) {
	const struct aiComponent *comp;
	size_t l;
	for (comp = entry->spec, l = 0; comp->cset; l+= (comp->opt == MAN ? comp->min : 0), comp++);
	return l;
}
static inline __ATTR_PURE size_t aiEntryMaxLength(const struct aiEntry* const entry) {
	const struct aiComponent *comp;
	size_t l;
	for (comp = entry->spec, l = 0; comp->cset; l+= comp->max, comp++);
	return l;
}


/*
 * AI length and content check (no "^") used by parsers prior to performing
 * component-based validation since reporting issues such as checksum failure
 * isn't helpful when the AI is too long
 *
 */
bool gs1_aiValLengthContentCheck(gs1_encoder* const ctx, const char* const ai, const size_t ailen, const struct aiEntry* const entry, const char* const aiVal, const size_t vallen) {

	assert(ctx);
	assert(entry);
	assert(aiVal);

	if (vallen < aiEntryMinLength(entry)) {
		SET_ERR_V(AI_VALUE_IS_TOO_SHORT, (int)ailen, ai);
		return false;
	}

	if (vallen > aiEntryMaxLength(entry)) {
		SET_ERR_V(AI_VALUE_IS_TOO_LONG, (int)ailen, ai);
		return false;
	}

	// Also forbid data "^" characters at this stage so we don't conflate with FNC1
	if (memchr(aiVal, '^', vallen) != NULL) {
		SET_ERR_V(AI_CONTAINS_ILLEGAL_CARAT_CHARACTER, (int)ailen, ai);
		return false;
	}

	return true;

}


/*
 *  Append an extracted AI value pair to the AI data, enforcing the AI count limit
 *
 */
bool gs1_appendAIvalue(gs1_encoder* const ctx, const aiValueKind_t kind, const struct aiEntry* const entry, const char* const ai, const uint8_t ailen, const char* const value, const uint16_t vallen, const uint8_t dlPathOrder) {

	if (ctx->numAIs >= MAX_AIS) {
		SET_ERR(TOO_MANY_AIS);
		return false;
	}

	ctx->aiData[ctx->numAIs++] = (struct aiValue) {
		.kind = kind,
		.aiEntry = entry,
		.ai = ai,
		.ailen = ailen,
		.value = value,
		.vallen = vallen,
		.dlPathOrder = dlPathOrder
	};

	return true;

}


/*
 * Convert bracketed AI syntax data to regular AI data string with ^ = FNC1
 *
 */
bool gs1_parseAIdata(gs1_encoder* const ctx, const char* const aiData, const size_t aiDataLen, char* const dataStr, const size_t dataStrCap) {

	const char *p = aiData;
	const char* const end = aiData + aiDataLen;
	bool fnc1req = true;
	size_t dataStr_len = 0;
	size_t outval_len;

	assert(ctx);
	assert(aiData);

	*dataStr = '\0';
	ctx->err = gs1_encoder_eNO_ERROR;
	*ctx->errMsg = '\0';
	ctx->linterErr = GS1_LINTER_OK;
	*ctx->linterErrMarkup = '\0';

	DEBUG_PRINT("\nParsing AI data: %.*s\n", (int)aiDataLen, p);

	while (p < end) {

		const struct aiEntry *entry;
		const char *outai, *outval, *r, *ai;
		size_t ailen;

		if (*p++ != '(') goto fail; 			// Expect start of AI
		if (!(r = memchr(p, ')', (size_t)(end - p)))) goto fail;	// Find end of AI
		ailen = (size_t)(r-p);
		entry = gs1_lookupAIentry(ctx, p, ailen);
		if (entry == NULL) {
			SET_ERR_V(AI_UNRECOGNISED, (int)ailen, p);
			goto fail;
		}
		ai = p;

		if (fnc1req)
			writeDataStr("^", 1, &dataStr_len);	// Write FNC1, if required
		outai = dataStr + dataStr_len;			// Record the current start of the output AI
		writeDataStr(p, ailen, &dataStr_len);		// Might be an "unknown AI"
		fnc1req = entry->fnc1;				// Record whether FNC1 required before next AI

		if (++r == end) goto fail;			// Advance to start of AI value and fail if at end

		outval = dataStr + dataStr_len;			// Record the current start of the output value

again:

		p = r;
		while (p < end && *p != '(') p++;		// Next AI or end if no more AIs

		if (p < end && *(p-1) == '\\') {			// This bracket is an escaped data character
			writeDataStr(r, (size_t)(p-r-1), &dataStr_len);	// Write up to the escape character
			writeDataStr("(", 1, &dataStr_len);		// Write the data bracket
			r = p+1;					// And keep going
			goto again;
		}

		writeDataStr(r, (size_t)(p-r), &dataStr_len);	// Write the remainder of the value

		// Perform certain checks at parse time, before processing the
		// components with the linters
		outval_len = dataStr_len - (size_t)(outval - dataStr);
		if (!gs1_aiValLengthContentCheck(ctx, ai, ailen, entry, outval, outval_len))
			goto fail;

		// Update the AI data
		if (!gs1_appendAIvalue(ctx, aiValue_aival, entry, outai, (uint8_t)ailen, outval, (uint16_t)outval_len, DL_PATH_ORDER_ATTRIBUTE))
			goto fail;

	}

	DEBUG_PRINT("Parsing AI data successful: %s\n", dataStr);

	// Now validate the data that we have written
	return gs1_processAIdata(ctx, dataStr, false);

fail:

	if (*ctx->errMsg == '\0')
		SET_ERR(AI_PARSE_FAILED);

	DEBUG_PRINT("Parsing AI data failed: %s\n", ctx->errMsg);

	*dataStr = '\0';
	return false;

}


// Value length the parser consumes for a NO_FNC1 AI: derived from the value
// where the AI has a derived length (e.g. retired AI 23), else sum of component maxima.
static __ATTR_PURE size_t aiPredefinedLength(const struct aiEntry *const entry,
					     const char *const ai, const char *const value) {

	const derived_length_t derived = entry->ailen == 2 ? aiDerivedLengthFn(ai) : NULL;	// The AI itself, since a two-digit range spans prefixes
	const struct aiComponent *comp;
	size_t total = 0;

	if (derived)
		return derived(value);

	for (comp = entry->spec; comp->cset; comp++)
		total += comp->max;
	return total;

}


/*
 *  The AI that a parser recorded as starting at the given position of the data
 *  string that it wrote, or NULL if none. The search starts after the previous
 *  match, since AIs are recorded in the order they are written.
 *
 */
static const struct aiValue* parsedAIvalue(const gs1_encoder* const ctx, const char* const ai, int* const next) {

	int i;

	for (i = *next; i < ctx->numAIs; i++)
		if (ctx->aiData[i].ai == ai)
			break;
	if (i == ctx->numAIs) return NULL;

	*next = i + 1;
	return &ctx->aiData[i];

}


/*
 *  Validate regular AI data ("^...") and optionally extract AIs
 *
 */
bool gs1_processAIdata(gs1_encoder* const ctx, const char* const dataStr, const bool extractAIs) {

	const char *p;
	int next = 0;

	assert(ctx);
	assert(dataStr);

	ctx->err = gs1_encoder_eNO_ERROR;
	*ctx->errMsg = '\0';
	ctx->linterErr = GS1_LINTER_OK;
	*ctx->linterErrMarkup = '\0';

	p = dataStr;

	// Ensure FNC1 in first
	if (!*p || *p++ != '^') {
		SET_ERR(MISSING_FNC1_IN_FIRST_POSITION);
		return false;
	}

	// Must have some AI data
	if (!*p) {
		SET_ERR(AI_DATA_EMPTY);
		return false;
	}

	while (*p) {

		const char *r, *ai;
		const struct aiEntry *entry;
		const struct aiValue *parsed = NULL;
		size_t ailen, vallen;

		/* Find AI that matches a prefix of our data
		 *
		 * We cannot allow unknown AIs of *unknown AI length* when
		 * extracting AIs from a raw data string because we are unable
		 * to differentiate the AI from its value without knowing a
		 * priori the AI's length.
		 *
		 */
		if ((entry = gs1_lookupAIentry(ctx, p, 0)) == NULL ||
		    (extractAIs && entry == &unknownAI)) {
			SET_ERR_V(NO_AI_FOR_PREFIX, p);
			return false;
		}

		// Save start of AI for AI data then jump over
		ai = p;
		ailen = entry->ailen;
		if (!extractAIs) {		// Data written by a parser must be read back as it was parsed
			parsed = parsedAIvalue(ctx, ai, &next);
			assert(parsed && (entry == &unknownAI || parsed->ailen == ailen));	// Every earlier value was read back at its parsed length
			if (unlikely(!parsed || (entry != &unknownAI && parsed->ailen != ailen))) goto inconsistent;	// Defensive
			ailen = parsed->ailen;	// Unknown AIs of unknown length have none in the table
		}
		p += ailen;

		// r points to the next FNC1 or end of string...
		r = p;
		while (*r && *r != '^') r++;

		// ...or to the predefined-length boundary if no FNC1 is expected
		if (entry->fnc1 == NO_FNC1) {
			const char *l = p + aiPredefinedLength(entry, ai, p);
			if (l < r)
				r = l;
		}

		// Validate and return how much was consumed
		if ((vallen = validate_ai_val(ctx, ai, ailen, entry, p, r)) == 0)
			return false;
		if (unlikely(parsed && parsed->vallen != vallen))	// E.g. a value that differs from its derived length
			goto inconsistent;

		// Add to the aiData
		if (extractAIs &&
		    !gs1_appendAIvalue(ctx, aiValue_aival, entry, ai, (uint8_t)ailen, p, (uint16_t)vallen, DL_PATH_ORDER_ATTRIBUTE))
			return false;

		// After AIs requiring FNC1, we expect to find an FNC1 or be at the end
		p += vallen;
		if (entry->fnc1 && *p != '^' && *p != '\0') {
			SET_ERR_V(AI_DATA_IS_TOO_LONG, (int)ailen, ai);
			return false;
		}

		// Skip FNC1, even at end of fixed-length AIs
		if (*p == '^')
			p++;

	}

	return true;

inconsistent:

	SET_ERR(AI_PARSE_FAILED);
	return false;

}


/*
 * AI validation routine that process the "ex" attributes of an AI table entry
 * to ensure that AIs that are mutually exclusive do not appear in the data.
 *
 */
static bool validateAImutex(gs1_encoder* const ctx) {

	int i;

	assert(ctx);
	assert(ctx->numSortedAIs <= MAX_AIS);

	// Use sorted AI array to skip non-AI values entirely
	for (i = 0; i < ctx->numSortedAIs; i++) {

		const struct aiValue* const ai = ctx->sortedAIs[i];
		gs1_tok_t tok;
		bool more;

		assert(ai->aiEntry);

		tok = (gs1_tok_t) { .len = 0 };
		for (more = gs1_tokenise(ai->aiEntry->attrs, ' ', &tok); more; more = gs1_tokenise(NULL, ' ', &tok)) {

			gs1_tok_t tok2;
			bool more2;

			if (strncmp(tok.ptr, "ex=", 3) != 0)
				continue;

			tok2 = (gs1_tok_t) { .len = tok.len - 3 };
			for (more2 = gs1_tokenise(tok.ptr + 3, ',', &tok2); more2; more2 = gs1_tokenise(NULL, ',', &tok2)) {

				const struct aiValue *matchedAI;

				assert(tok2.len >= MIN_AI_LEN && tok2.len <= MAX_AI_LEN);

				if (!gs1_existsInAIdata(ctx, tok2.ptr, tok2.len, ai->ai, &matchedAI))
					continue;

				SET_ERR_V(INVALID_AI_PAIRS, ai->ailen, ai->ai, matchedAI->ailen, matchedAI->ai);
				return false;

			}

		}

	}

	return true;

}


/*
 * AI validation routine that process the "req" attributes of an AI table entry
 * to ensure that all AIs required to satisfy some other AI exist in the data.
 *
 */
static bool validateAIrequisites(gs1_encoder* const ctx) {

	int i;

	assert(ctx);
	assert(ctx->numSortedAIs <= MAX_AIS);

	// Use sorted AI array to skip non-AI values entirely
	for (i = 0; i < ctx->numSortedAIs; i++) {

		const struct aiValue* const ai = ctx->sortedAIs[i];
		gs1_tok_t tok;
		bool more;

		assert(ai->aiEntry);

		tok = (gs1_tok_t) { .len = 0 };
		for (more = gs1_tokenise(ai->aiEntry->attrs, ' ', &tok); more; more = gs1_tokenise(NULL, ' ', &tok)) {

			bool satisfied = true;
			gs1_tok_t tok2;
			bool more2;

			if (strncmp(tok.ptr, "req=", 4) != 0)
				continue;

			tok2 = (gs1_tok_t) { .len = tok.len - 4 };
			for (more2 = gs1_tokenise(tok.ptr + 4, ',', &tok2); more2; more2 = gs1_tokenise(NULL, ',', &tok2)) {

				gs1_tok_t tok3;
				bool more3;

				satisfied = true;

				// All members of a group (e.g. "01+21") must be present
				tok3 = (gs1_tok_t) { .len = tok2.len };
				for (more3 = gs1_tokenise(tok2.ptr, '+', &tok3); more3; more3 = gs1_tokenise(NULL, '+', &tok3))
					if (!gs1_existsInAIdata(ctx, tok3.ptr, tok3.len, ai->ai, NULL))
						satisfied = false;

				if (satisfied)		// Any wholly satisfied group is sufficient for req
					break;

			}

			if (!satisfied) {	/* Loop finished without satisfying one of the AI groups in "req" */
				SET_ERR_V(REQUIRED_AIS_NOT_SATISFIED, ai->ailen, ai->ai, (int)(tok.len - 4), tok.ptr + 4);
				return false;
			}

		}

	}

	return true;

}


/*
 * AI validation routine that ensure that any repeated AIs in the data have the
 * same value. (Repeated AIs may occur when the AI data from reads of multiple
 * symbol carriers on the same label is concatenated.)
 *
 */
static bool validateAIrepeats(gs1_encoder* const ctx) {

	int i;

	assert(ctx);
	assert(ctx->numAIs <= MAX_AIS);

	// If there's 0 or 1 AI, there can't be any repeats
	if (ctx->numSortedAIs <= 1)
		return true;

	for (i = 0; i < ctx->numSortedAIs - 1; i++) {

		const struct aiValue* const ai = ctx->sortedAIs[i];
		const struct aiValue* const ai2 = ctx->sortedAIs[i+1];

		// Check if consecutive sorted AIs have same AI but different values
		if (ai->ailen == ai2->ailen && strncmp(ai->ai, ai2->ai, ai->ailen) == 0 &&
		   (ai->vallen != ai2->vallen || strncmp(ai->value, ai2->value, ai->vallen) != 0)) {
			SET_ERR_V(INSTANCES_OF_AI_HAVE_DIFFERENT_VALUES, ai->ailen, ai->ai);
			return false;
		}

	}

	return true;

}


/*
 * AI validation routine that enforces that AIs (253), (255) and (8003) include
 * a serial component when used with a (8030) digital signature.
 *
 */
static bool validateDigSigRequiresSerialisedKey(gs1_encoder* const ctx) {

	static const char* serialAIs[] = { "253", "255", "8003" };
	size_t i;

	assert(ctx);
	assert(ctx->numAIs <= MAX_AIS);

	if (!gs1_existsInAIdata(ctx, "8030", 4, NULL, NULL))
		return true;

	for (i = 0; i < sizeof(serialAIs)/sizeof(serialAIs[0]); i++) {

		const struct aiValue *ai = NULL;

		if (gs1_existsInAIdata(ctx, serialAIs[i], strlen(serialAIs[i]), NULL, &ai) && ai &&	// Matching entry
		    ai->vallen == aiEntryMinLength(ai->aiEntry)) {
			SET_ERR_V(SERIAL_NOT_PRESENT, ai->ailen, ai->ai);
			return false;
		}

	}

	return true;

}


/*
 *  Execute each enabled validation function in turn
 *
 */
bool gs1_validateAIs(gs1_encoder* const ctx) {

	int i;

	// Sort AIs to enable efficient validation checks
	gs1_sortAIs(ctx);

	for (i = 0; i < gs1_encoder_vNUMVALIDATIONS; i++) {

		const struct validationEntry v = ctx->validationTable[i];

		if (v.enabled && v.fn && !v.fn(ctx))
			return false;

	}

	return true;

}


void gs1_loadValidationTable(gs1_encoder* const ctx) {

#define ENTRY(n,l,e,f) ctx->validationTable[n] =			\
		(struct validationEntry){ .locked = l, .enabled = e, .fn = f };

	//     enum exported in public API           locked  enabled  fn
	ENTRY( gs1_encoder_vMUTEX_AIS,               true,   true,    validateAImutex                     );
	ENTRY( gs1_encoder_vREQUISITE_AIS,           false,  true,    validateAIrequisites                );
	ENTRY( gs1_encoder_vREPEATED_AIS,            true,   true,    validateAIrepeats                   );
	ENTRY( gs1_encoder_vDIGSIG_SERIAL_KEY,       true,   true,    validateDigSigRequiresSerialisedKey );
	ENTRY( gs1_encoder_vUNKNOWN_AI_NOT_DL_ATTR,  false,  true,    NULL                                );

#undef ENTRY

}


#ifdef UNIT_TESTS

#define TEST_NO_MAIN
#include "acutest.h"
#include "unittest.h"


// Whether an entry's range includes the given AI
static bool entryHasAI(const struct aiEntry* const entry, const char* const ai) {
	const size_t last = (size_t)entry->ailen - 1;
	return entry->ailen == strlen(ai) && memcmp(entry->aiFirst, ai, last) == 0 &&
	       ai[last] >= entry->aiFirst[last] && ai[last] <= entry->aiLastDigit;
}


void test_ai_lookupAIentry(void) {

	gs1_encoder* ctx;
	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

	TEST_CHECK(entryHasAI(gs1_lookupAIentry(ctx, "01",     2), "01"));		// Exact lookup, data following
	TEST_CHECK(entryHasAI(gs1_lookupAIentry(ctx, "011234", 2), "01"));		// Exact lookup, data following
	TEST_CHECK(entryHasAI(gs1_lookupAIentry(ctx, "011234", 0), "01"));		// Prefix lookup, data following
	TEST_CHECK(entryHasAI(gs1_lookupAIentry(ctx, "8012",   0), "8012"));	// Prefix lookup, data following

	TEST_CHECK(gs1_lookupAIentry(ctx, "2345XX", 4) == NULL);			// No such AI (2345)
	TEST_CHECK(gs1_lookupAIentry(ctx, "234XXX", 3) == NULL);			// No such AI (234)
	TEST_CHECK(gs1_lookupAIentry(ctx, "23XXXX", 2) == NULL);			// No such AI (23)
	TEST_CHECK(gs1_lookupAIentry(ctx, "2XXXXX", 1) == NULL);			// No such AI (2)
	TEST_CHECK(gs1_lookupAIentry(ctx, "XXXXXX", 0) == NULL);			// No matching prefix
	TEST_CHECK(gs1_lookupAIentry(ctx, "234567", 0) == NULL);			// No matching prefix

	TEST_CHECK(entryHasAI(gs1_lookupAIentry(ctx, "235XXX", 0), "235"));	// Matching prefix
	TEST_CHECK(gs1_lookupAIentry(ctx, "235XXX", 2) == NULL);			// No such AI (23), even though data starts 235
	TEST_CHECK(gs1_lookupAIentry(ctx, "235XXX", 1) == NULL);			// No such AI (2), even though data starts 235

	TEST_CHECK(entryHasAI(gs1_lookupAIentry(ctx, "37123", 2), "37"));		// Exact lookup
	TEST_CHECK(gs1_lookupAIentry(ctx, "37123", 3) == NULL);				// No such AI (371), even though there is AI (37)
	TEST_CHECK(gs1_lookupAIentry(ctx, "37123", 1) == NULL);				// No such AI (3), even though there is AI (37)

	gs1_encoder_setPermitUnknownAIs(ctx, true);
	TEST_CHECK(gs1_lookupAIentry(ctx, "89", 2) == &unknownAI);			// No such AI (89), but permitting unknown AIs so we vivify it requiring FNC1
	TEST_CHECK(gs1_lookupAIentry(ctx, "011", 3) == NULL);				// Ditto for (011), but we can't vivify it since known (01) is a prefix match

	TEST_CHECK(gs1_lookupAIentry(ctx, "800", 3) == NULL);				// Don't vivify (800) which is a prefix of existing (8001)
	TEST_CHECK(gs1_lookupAIentry(ctx, "80", 2) == NULL);				// Nor (80) for the same reason

	TEST_CHECK(gs1_lookupAIentry(ctx, "399", 3) == NULL);				// Don't vivify (399) since AI prefix "39" is defined as having length 4
	TEST_CHECK(gs1_lookupAIentry(ctx, "3999", 4) == &unknownAI4);			// So (3999) is okay

	TEST_CHECK(gs1_lookupAIentry(ctx, "2367", 4) == NULL);				// Don't vivify (2367) since AI prefix "23" is defined as having length 3
	TEST_CHECK(gs1_lookupAIentry(ctx, "236", 3) == &unknownAI3);			// So (236) is okay, requiring FNC1

	TEST_CHECK(gs1_lookupAIentry(ctx, "4199", 4) == NULL);				// Don't vivify (4199) since AI prefix "41" is defined as having length 3
	TEST_CHECK(gs1_lookupAIentry(ctx, "419", 3) == &unknownAI3fixed13);		// So (419) is okay, not requiring FNC1

	TEST_CHECK(gs1_lookupAIentry(ctx, "23XABC", 0) == NULL);			// Don't vivify when non-digit in AI position (prefix "23" = len 3, "23X" has non-digit)
	TEST_CHECK(gs1_lookupAIentry(ctx, "3199", 4) == &unknownAI4fixed6);		// Vivify (3199) as fixed-6 since prefix "31" has value length 6

	gs1_encoder_free(ctx);

}


static void do_test_existsInAIdata(gs1_encoder* const ctx, const char* const file, const int line, const bool should_succeed, const char* const dataStr, const char* const needle, const char* const ignore, const char* const expect) {

	char casename[256];
	const struct aiValue* match = NULL;

	snprintf(casename, sizeof(casename), "%s:%d: %s | +(%s) | -(%s)", file, line, dataStr, needle, ignore ? ignore : "");
	TEST_CASE(casename);

	ctx->numAIs = 0;
	ctx->numSortedAIs = 0;
	TEST_ASSERT(gs1_encoder_setAIdataStr(ctx, dataStr));

	TEST_CHECK((gs1_existsInAIdata(ctx, needle, strlen(needle), ignore, (expect != NULL ? &match : NULL))) ^ (!should_succeed));

	if (expect != NULL) {
		TEST_ASSERT(match != NULL);
		TEST_CHECK(match->ailen == strlen(expect) && memcmp(match->ai, expect, match->ailen) == 0);
		TEST_MSG("Expected to match '%s' but got '%.*s'", expect, (int)match->ailen, match->ai);
	}

}

void test_ai_unknownAIsOfUnknownLength(void) {

	gs1_encoder* ctx;
	char in[128];

	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);
	gs1_encoder_setPermitUnknownAIs(ctx, true);

	// The value may be as long as that of any other AI, and is not counted from the AI itself
	memcpy(in, "(041)", 5);
	memset(in + 5, 'A', MAX_AI_VALUE_LEN);
	in[5 + MAX_AI_VALUE_LEN] = '\0';
	TEST_ASSERT(gs1_encoder_setAIdataStr(ctx, in));
	TEST_CHECK(strcmp(gs1_encoder_getAIdataStr(ctx), in) == 0);
	in[5 + MAX_AI_VALUE_LEN] = 'A';
	in[6 + MAX_AI_VALUE_LEN] = '\0';
	TEST_CHECK(!gs1_encoder_setAIdataStr(ctx, in));
	TEST_CHECK(strcmp(gs1_encoder_getErrMsg(ctx), "AI (041) value is too long") == 0);

#if MAX_DATA >= 32 + MAX_AI_VALUE_LEN	// "https://a/01/12312312312333?041=" then the value
	{
		char uri[32 + MAX_AI_VALUE_LEN + 1];
		memcpy(uri, "https://a/01/12312312312333?041=", 32);
		memset(uri + 32, 'A', MAX_AI_VALUE_LEN);
		uri[32 + MAX_AI_VALUE_LEN] = '\0';
		gs1_encoder_setValidationEnabled(ctx, gs1_encoder_vUNKNOWN_AI_NOT_DL_ATTR, false);
		TEST_CHECK(gs1_encoder_setDataStr(ctx, uri));
		gs1_encoder_setValidationEnabled(ctx, gs1_encoder_vUNKNOWN_AI_NOT_DL_ATTR, true);
	}
#endif

	// Errors name the AI
	TEST_CHECK(!gs1_encoder_setAIdataStr(ctx, "(041)X^"));
	TEST_CHECK(strcmp(gs1_encoder_getErrMsg(ctx), "AI (041) contains illegal ^ character") == 0);
	TEST_CHECK(!gs1_encoder_setAIdataStr(ctx, "(01)09521234543213|(0414)X|Y"));	// Second "|" is data
	TEST_CHECK(strncmp(gs1_encoder_getErrMsg(ctx), "AI (0414): ", 11) == 0);
	TEST_MSG("Got: %s", gs1_encoder_getErrMsg(ctx));
	TEST_CHECK(strcmp(gs1_encoder_getErrMarkup(ctx), "(0414)X|||Y") == 0);
	TEST_MSG("Got markup: %s", gs1_encoder_getErrMarkup(ctx));

	gs1_encoder_free(ctx);

}


void test_ai_rangedAIs(void) {

	static const struct {
		const char *ai;
		size_t ailen;
		const char *title;		// NULL if unknown
	} lookups[] = {
		{ "3100",       4, "NET WEIGHT (kg)" },	// First AI of range
		{ "3103",       4, "NET WEIGHT (kg)" },
		{ "3105",       4, "NET WEIGHT (kg)" },	// Last AI of range
		{ "3106",       4, NULL              },	// Beyond the range
		{ "3105123456", 0, "NET WEIGHT (kg)" },	// Prefix lookup
		{ "3106123456", 0, NULL              },
		{ "3110",       4, "LENGTH (m)"      },	// First AI of next range
		{ "3943",       4, "PRCNT OFF"       },
		{ "3944",       4, NULL              },
		{ "91",         2, "INTERNAL"        },
		{ "99",         2, "INTERNAL"        },
	};
	gs1_encoder* ctx;
	const struct aiEntry *entry;
	char **hri;
	size_t i;

	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

	for (i = 0; i < SIZEOF_ARRAY(lookups); i++) {
		TEST_CASE(lookups[i].ai);
		entry = gs1_lookupAIentry(ctx, lookups[i].ai, lookups[i].ailen);
		if (!lookups[i].title) {
			TEST_CHECK(entry == NULL);
			continue;
		}
		TEST_ASSERT(entry != NULL);
		assert(entry);
		TEST_CHECK(entry->ailen == (lookups[i].ailen != 0 ? lookups[i].ailen : 4));
		TEST_CHECK(strcmp(entry->title, lookups[i].title) == 0);
	}
	TEST_CASE("Processing");

	gs1_encoder_setPermitUnknownAIs(ctx, true);
	TEST_CHECK((entry = gs1_lookupAIentry(ctx, "3106", 4)) != NULL && strcmp(entry->title, "UNKNOWN") == 0);
	gs1_encoder_setPermitUnknownAIs(ctx, false);

	// AI data, HRI and attributes for an AI within a range
	TEST_CHECK(gs1_encoder_setAIdataStr(ctx, "(01)12312312312333(3103)000195"));
	TEST_CHECK(strcmp(gs1_encoder_getDataStr(ctx), "^01123123123123333103000195") == 0);
	gs1_encoder_setIncludeDataTitlesInHRI(ctx, true);
	TEST_ASSERT(gs1_encoder_getHRI(ctx, &hri) == 2);
	TEST_CHECK(strcmp(hri[1], "NET WEIGHT (kg) (3103) 000195") == 0);
	gs1_encoder_setIncludeDataTitlesInHRI(ctx, false);
	TEST_CHECK(!gs1_encoder_setAIdataStr(ctx, "(01)12312312312333(3101)000001(3103)000002"));
	TEST_CHECK(ctx->err == gs1_encoder_eINVALID_AI_PAIRS);
	TEST_CHECK(!gs1_encoder_setAIdataStr(ctx, "(3103)000195"));
	TEST_CHECK(ctx->err == gs1_encoder_eREQUIRED_AIS_NOT_SATISFIED);

	gs1_encoder_free(ctx);

}


void test_ai_sortAIs(void) {

	static const char* const tests[] = {
		"(01)12345678901231",
		"(8020)ABC(400)PO(3103)000123(253)9501101020016(21)SER(17)251231(10)LOT(01)12345678901231(00)123456789012345675",
		"(91)A(10)LOT(91)A(01)12345678901231(10)LOT(7003)2512312359(01)12345678901231",
		"(041)X(0414)Y(041)Z(04)W",		// Unknown AIs sharing a prefix
	};
	gs1_encoder* ctx;
	char out[256];
	size_t i;
	int k;

	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);
	gs1_encoder_setPermitUnknownAIs(ctx, true);

	for (i = 0; i < SIZEOF_ARRAY(tests); i++) {
		TEST_CASE(tests[i]);
		ctx->numAIs = 0;
		ctx->numSortedAIs = 0;
		TEST_ASSERT(gs1_parseAIdata(ctx, tests[i], strlen(tests[i]), out, sizeof(out)-1));
		gs1_sortAIs(ctx);
		TEST_CHECK(ctx->numSortedAIs == ctx->numAIs);
		for (k = 1; k < ctx->numSortedAIs; k++) {
			const struct aiValue* const a = ctx->sortedAIs[k-1], * const b = ctx->sortedAIs[k];
			const int cmp = memcmp(a->ai, b->ai, a->ailen < b->ailen ? a->ailen : b->ailen);
			TEST_CHECK(cmp < 0 || (cmp == 0 && a->ailen <= b->ailen));
			TEST_MSG("(%.*s) precedes (%.*s)", a->ailen, a->ai, b->ailen, b->ai);
		}
	}

	gs1_encoder_free(ctx);

}


void test_ai_existsInAIdata(void) {

	gs1_encoder* ctx;

	static const char* dataStr1 = "(01)12345678901231";
	static const char* dataStr2 = "(98)DEF(97)GHI(96)JKL(95)MNO";
	static const char* dataStr3 = "(01)12345678901231(235)ABC123(8002)123456";

	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

#define test_existsInAIdata(s, d, n, i, e) do {					\
	do_test_existsInAIdata(ctx, __FILE__, __LINE__, s, d, n, i, e);		\
} while (0)

	test_existsInAIdata(true,  dataStr1, "01",   NULL, "01");
	test_existsInAIdata(true,  dataStr1, "01",   "99", "01");
	test_existsInAIdata(false, dataStr1, "01",   "01", NULL); 	// Never match on ignore
	test_existsInAIdata(false, dataStr1, "02",   NULL, NULL);
	test_existsInAIdata(true,  dataStr1, "0n",   NULL, "01");
	test_existsInAIdata(false, dataStr1, "0nn",  NULL, NULL);
	test_existsInAIdata(false, dataStr1, "0nnn", NULL, NULL);
	test_existsInAIdata(false, dataStr1, "01n",  NULL, NULL);
	test_existsInAIdata(false, dataStr1, "01nn", NULL, NULL);
	test_existsInAIdata(false, dataStr1, "n0",   NULL, NULL);	// Mask must be at end
	test_existsInAIdata(false, dataStr1, "n0n",  NULL, NULL);

	test_existsInAIdata(false, dataStr2, "01", NULL, NULL);
	test_existsInAIdata(false, dataStr2, "94", NULL, NULL);
	test_existsInAIdata(true,  dataStr2, "95", NULL, "95");
	test_existsInAIdata(true,  dataStr2, "96", NULL, "96");
	test_existsInAIdata(true,  dataStr2, "97", NULL, "97");
	test_existsInAIdata(true,  dataStr2, "98", NULL, "98");
	test_existsInAIdata(false, dataStr2, "99", NULL, NULL);
	test_existsInAIdata(true,  dataStr2, "9n", NULL, NULL);		// Matched value is meaningless due to dups

	test_existsInAIdata(true,  dataStr3, "01",   NULL, "01");
	test_existsInAIdata(false, dataStr3, "nn",   NULL, NULL);
	test_existsInAIdata(true,  dataStr3, "235",  NULL, "235");
	test_existsInAIdata(false, dataStr3, "23",   NULL, NULL);
	test_existsInAIdata(false, dataStr3, "2n",   NULL, NULL);
	test_existsInAIdata(true,  dataStr3, "23n",  NULL, "235");
	test_existsInAIdata(true,  dataStr3, "2nn",  NULL, "235");
	test_existsInAIdata(false, dataStr3, "nnn",  NULL, NULL);
	test_existsInAIdata(true,  dataStr3, "8002", NULL, "8002");
	test_existsInAIdata(true,  dataStr3, "800n", NULL, "8002");
	test_existsInAIdata(true,  dataStr3, "80nn", NULL, "8002");
	test_existsInAIdata(true,  dataStr3, "8nnn", NULL, "8002");
	test_existsInAIdata(false, dataStr3, "nnnn", NULL, NULL);
	test_existsInAIdata(false, dataStr3, "800",  NULL, NULL);
	test_existsInAIdata(false, dataStr3, "80n",  NULL, NULL);
	test_existsInAIdata(false, dataStr3, "80",   NULL, NULL);
	test_existsInAIdata(false, dataStr3, "8n",   NULL, NULL);

	gs1_encoder_setPermitUnknownAIs(ctx, true);
	test_existsInAIdata(true,  "(04)W(041)X",       "041", NULL, "041");	// Unknown AIs sharing a prefix
	test_existsInAIdata(true,  "(04)W(04)W(041)X",  "041", NULL, "041");
	test_existsInAIdata(true,  "(041)X(0414)Y",     "041", NULL, "041");
	test_existsInAIdata(true,  "(04)W(041)X(0414)Y", "04", NULL, "04");
	test_existsInAIdata(false, "(04)W(0414)Y",      "041", NULL, NULL);

	gs1_encoder_free(ctx);

#undef test_existsInAIdata

}


void test_ai_checkAIlengthByPrefix(void) {

	gs1_encoder* ctx;
	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

	TEST_CHECK(aiLengthByPrefix(ctx, "00") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "01") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "02") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "10") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "11") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "12") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "13") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "15") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "16") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "17") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "20") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "21") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "22") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "23") == 3);
	TEST_CHECK(aiLengthByPrefix(ctx, "24") == 3);
	TEST_CHECK(aiLengthByPrefix(ctx, "25") == 3);
	TEST_CHECK(aiLengthByPrefix(ctx, "30") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "31") == 4);
	TEST_CHECK(aiLengthByPrefix(ctx, "32") == 4);
	TEST_CHECK(aiLengthByPrefix(ctx, "33") == 4);
	TEST_CHECK(aiLengthByPrefix(ctx, "34") == 4);
	TEST_CHECK(aiLengthByPrefix(ctx, "35") == 4);
	TEST_CHECK(aiLengthByPrefix(ctx, "36") == 4);
	TEST_CHECK(aiLengthByPrefix(ctx, "37") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "39") == 4);
	TEST_CHECK(aiLengthByPrefix(ctx, "40") == 3);
	TEST_CHECK(aiLengthByPrefix(ctx, "41") == 3);
	TEST_CHECK(aiLengthByPrefix(ctx, "42") == 3);
	TEST_CHECK(aiLengthByPrefix(ctx, "43") == 4);
	TEST_CHECK(aiLengthByPrefix(ctx, "70") == 4);
	TEST_CHECK(aiLengthByPrefix(ctx, "71") == 3);
	TEST_CHECK(aiLengthByPrefix(ctx, "72") == 4);
	TEST_CHECK(aiLengthByPrefix(ctx, "80") == 4);
	TEST_CHECK(aiLengthByPrefix(ctx, "81") == 4);
	TEST_CHECK(aiLengthByPrefix(ctx, "82") == 4);
	TEST_CHECK(aiLengthByPrefix(ctx, "90") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "91") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "92") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "93") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "94") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "95") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "96") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "97") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "98") == 2);
	TEST_CHECK(aiLengthByPrefix(ctx, "99") == 2);

	gs1_encoder_free(ctx);

}


void test_ai_AItableVsPrefixLength(void) {
	const struct aiEntry *entry;

	gs1_encoder* ctx;
	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

	for (entry = ctx->aiTable; *entry->aiFirst; entry++) {
		TEST_CASE_("%.*s", (int)entry->ailen, entry->aiFirst);
		TEST_CHECK(entry->ailen == aiLengthByPrefix(ctx, entry->aiFirst));
		TEST_MSG("Expected %d; Got %d", aiLengthByPrefix(ctx, entry->aiFirst), entry->ailen);
	}

	gs1_encoder_free(ctx);

}

void test_ai_AItableVsIsFNC1required(void) {
	const struct aiEntry *entry;

	gs1_encoder* ctx;
	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

	for (entry = ctx->aiTable; *entry->aiFirst; entry++) {
		TEST_CASE_("%.*s", (int)entry->ailen, entry->aiFirst);
		TEST_CHECK(entry->fnc1 == (valLengthByPrefix(entry->aiFirst) == 0));
		TEST_MSG("Prefix list: %d; AI table: %d", (valLengthByPrefix(entry->aiFirst) == 0), entry->fnc1);
	}

	gs1_encoder_free(ctx);

}

// The embedded AI table bypasses the Syntax Dictionary loader's per-entry
// caps on value, title and attrs lengths, which bound fixed-size buffers,
// and its check that each range ends at a digit no less than its start
void test_ai_AItableVsLoaderCaps(void) {
	const struct aiEntry *entry;

	gs1_encoder* ctx;
	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

	for (entry = ctx->aiTable; *entry->aiFirst; entry++) {
		TEST_CASE_("%.*s", (int)entry->ailen, entry->aiFirst);
		TEST_CHECK(aiEntryMaxLength(entry) <= MAX_AI_VALUE_LEN);
		TEST_MSG("Max value length %zu exceeds MAX_AI_VALUE_LEN", aiEntryMaxLength(entry));
		TEST_CHECK(strlen(entry->title) <= MAX_AI_TITLE_LEN);
		TEST_MSG("Title length %zu exceeds MAX_AI_TITLE_LEN", strlen(entry->title));
		TEST_CHECK(strlen(entry->attrs) <= MAX_AI_ATTR_LEN);
		TEST_MSG("Attrs length %zu exceeds MAX_AI_ATTR_LEN", strlen(entry->attrs));
		TEST_CHECK(entry->aiLastDigit >= entry->aiFirst[entry->ailen - 1] && entry->aiLastDigit <= '9');
		TEST_MSG("Range ends at '%c'", entry->aiLastDigit);
	}

	gs1_encoder_free(ctx);

}


#if !defined(EXCLUDE_SYNTAX_DICTIONARY_LOADER) && !defined(EXCLUDE_EMBEDDED_AI_TABLE)

// Render superscripts in ASCII, as build-embedded-ai-table.pl does for titles
static void asciiTitle(char *out, const char *title) {
	for (; *title; title++) {
		if (title[0] == '\xC2' && (title[1] == '\xB2' || title[1] == '\xB3')) {	// UTF-8 "²" or "³"
			*out++ = '^';
			*out++ = *++title == '\xB2' ? '2' : '3';
			continue;
		}
		*out++ = *title;
	}
	*out = '\0';
}

// The generated embedded table and the vendored Syntax Dictionary, as loaded, agree
void test_ai_embeddedVsLoadedTable(void) {
	struct aiEntry *sd;
	const struct aiEntry *e, *l;
	char title[MAX_AI_TITLE_LEN+1];
	int p, k;
	FILE *fp;

	gs1_encoder* ctx;

	if ((fp = fopen("gs1-syntax-dictionary.txt", "r")) == NULL)
		return;		// LCOV_EXCL_LINE: skipped when the Syntax Dictionary is not in the working directory
	fclose(fp);

	TEST_ASSERT((ctx = gs1_encoder_init_ex(NULL, NULL)) != NULL);
	assert(ctx);

	TEST_ASSERT((sd = gs1_loadSyntaxDictionary(ctx, "gs1-syntax-dictionary.txt")) != NULL);
	assert(sd);

	for (e = embedded_ai_table, l = sd; *e->aiFirst && *l->aiFirst; e++, l++) {
		TEST_CASE_("%.*s", (int)e->ailen, e->aiFirst);
		TEST_CHECK(e->ailen == l->ailen && memcmp(e->aiFirst, l->aiFirst, e->ailen) == 0);
		TEST_CHECK(e->aiLastDigit == l->aiLastDigit);
		TEST_CHECK(e->fnc1 == l->fnc1);
		TEST_CHECK(e->dlDataAttr == l->dlDataAttr);
		TEST_CHECK(l == sd || (l->spec == l[-1].spec) == (e->spec == e[-1].spec));	// Shares the previous entry's spec alike
		TEST_CHECK(strcmp(e->attrs, l->attrs) == 0);
		assert(strlen(l->title) <= MAX_AI_TITLE_LEN);
		asciiTitle(title, l->title);
		TEST_CHECK(strcmp(e->title, title) == 0);
		for (p = 0; p < MAX_SPEC_COMPONENTS; p++) {
			const struct aiComponent *ep = &e->spec[p], *lp = &l->spec[p];
			TEST_CHECK(ep->cset == lp->cset);
			TEST_MSG("Component %d", p);
			if (ep->cset == cset_none || lp->cset == cset_none)
				break;
			TEST_CHECK(ep->min == lp->min && ep->max == lp->max && ep->opt == lp->opt);
			TEST_MSG("Component %d", p);
			for (k = 0; k < MAX_LINTERS; k++) {
				TEST_CHECK(ep->linters[k] == lp->linters[k]);
				TEST_MSG("Component %d, linter %d", p, k);
				if (!ep->linters[k] || !lp->linters[k])
					break;
			}
		}
	}
	TEST_CASE("Table length");
	TEST_CHECK(*e->aiFirst == '\0' && *l->aiFirst == '\0');
	TEST_MSG("Tables differ in length");

	gs1_freeSyntaxDictionaryEntries(ctx, sd);
	GS1_ENCODERS_FREE(sd);
	gs1_encoder_free(ctx);

}

#endif


static void do_test_parseAIdata(gs1_encoder* const ctx, const char* const file, const int line, const gs1_encoder_err_t expect_err, const char* const aiData, const char* const expect) {

	const bool should_succeed = expect_err == gs1_encoder_eNO_ERROR;
	char out[256];
	char casename[256];

	snprintf(casename, sizeof(casename), "%s:%d: %s => %s", file, line, aiData, expect);
	TEST_CASE(casename);

	ctx->numAIs = 0;
	ctx->numSortedAIs = 0;
	TEST_CHECK(gs1_parseAIdata(ctx, aiData, strlen(aiData), out, sizeof(out)-1) ^ (!should_succeed));
	TEST_MSG("Given: %s; Got: %s; Expected: %s; Err: %s", aiData, out, expect, ctx->errMsg);
	TEST_CHECK(ctx->err == expect_err);
	TEST_MSG("Given: %s; Expected err: %d; Got err: %d (%s)", aiData, expect_err, ctx->err, ctx->errMsg);
	if (should_succeed) {
		gs1_sortAIs(ctx);
		TEST_CHECK(strcmp(out, expect) == 0);
		TEST_MSG("Given: %s; Got: %s; Expected: %s", aiData, out, expect);
	}

}


/*
 *  Convert a bracketed AI string to a regular AI string "^..."
 *
 */
void test_ai_parseAIdata(void) {

	gs1_encoder* ctx;
	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

#define test_parseAIdata(err, d, e) do {					\
	do_test_parseAIdata(ctx, __FILE__, __LINE__, gs1_encoder_e##err, d, e);	\
} while (0)

	test_parseAIdata(OK, "(01)12345678901231", "^0112345678901231");
	test_parseAIdata(OK, "(10)12345", "^1012345");
	test_parseAIdata(OK, "(01)12345678901231(10)12345", "^01123456789012311012345");	// No FNC1 after (01)
	test_parseAIdata(OK, "(3100)123456(10)12345", "^31001234561012345");			// No FNC1 after (3100)
	test_parseAIdata(OK, "(10)12345(11)991225", "^1012345^11991225");			// FNC1 after (10)
	test_parseAIdata(OK, "(3900)12345(11)991225", "^390012345^11991225");			// FNC1 after (3900)
	test_parseAIdata(OK, "(10)12345\\(11)991225", "^1012345(11)991225");			// Escaped bracket
	test_parseAIdata(OK, "(10)12345\\(", "^1012345(");					// At end if fine

	test_parseAIdata(OK, "(235)ABC", "^235ABC");						// X..28, FNC1-required, single AI
	test_parseAIdata(OK, "(01)12345678901231(235)XYZ", "^0112345678901231235XYZ");		// No FNC1 after (01) NO_FNC1
	test_parseAIdata(OK, "(01)12345678901231(235)XYZ(10)BATCH",
		"^0112345678901231235XYZ^10BATCH");						// FNC1 after (235) DO_FNC1
	test_parseAIdata(OK, "(235)ABCDEFGHIJKLMNOPQRSTUVWXYZ12", "^235ABCDEFGHIJKLMNOPQRSTUVWXYZ12");		// X..28 at max
	test_parseAIdata(AI_VALUE_IS_TOO_LONG, "(235)ABCDEFGHIJKLMNOPQRSTUVWXYZ123", "");	// Over max

	test_parseAIdata(AI_VALUE_IS_TOO_SHORT, "(10)(11)98765", "");				// Value must not be empty
	test_parseAIdata(AI_PARSE_FAILED, "(10)12345(11)", "");					// Value must not be empty
	test_parseAIdata(AI_UNRECOGNISED, "(1A)12345", "");					// AI must be numeric
	test_parseAIdata(AI_PARSE_FAILED, "1(12345", "");					// Must start with AI
	test_parseAIdata(AI_PARSE_FAILED, "12345", "");						// Must start with AI
	test_parseAIdata(AI_UNRECOGNISED, "()12345", "");					// AI too short
	test_parseAIdata(AI_UNRECOGNISED, "(1)12345", "");					// AI too short
	test_parseAIdata(AI_UNRECOGNISED, "(12345)12345", "");					// AI too long
	test_parseAIdata(AI_PARSE_FAILED, "(15", "");						// AI must terminate
	test_parseAIdata(AI_PARSE_FAILED, "(1", "");						// AI must terminate
	test_parseAIdata(AI_PARSE_FAILED, "(", "");						// AI must terminate
	test_parseAIdata(AI_VALUE_IS_TOO_LONG, "(01)123456789012312(10)12345", "");		// Fixed-length AI too long
	test_parseAIdata(AI_CONTAINS_ILLEGAL_CARAT_CHARACTER, "(10)12345^", "");		// Reject "^": Conflated with FNC1
	test_parseAIdata(AI_VALUE_IS_TOO_SHORT, "(17)9(90)217", "");				// Should not parse to ^7990217


	/*
	 *  MAX_AI_VALUE_LEN boundary: AI (99) accepts X..90
	 *
	 */
	{
		char inbuf[256];
		char expbuf[256];
		int j;

		memcpy(inbuf, "(99)", 4);
		for (j = 0; j < 90; j++)
			inbuf[4 + j] = 'A';
		inbuf[94] = '\0';

		memcpy(expbuf, "^99", 3);
		for (j = 0; j < 90; j++)
			expbuf[3 + j] = 'A';
		expbuf[93] = '\0';

		test_parseAIdata(OK, inbuf, expbuf);				// Exactly 90 chars

		inbuf[95] = '\0';
		inbuf[94] = 'A';
		test_parseAIdata(AI_VALUE_IS_TOO_LONG, inbuf, "");		// 91 chars, too long
	}


	/*
	 *  MAX_AIS boundary: 64 AIs using (99)
	 *
	 *  Call gs1_parseAIdata directly with a larger output buffer
	 *  since do_test_parseAIdata uses a 256-byte out buffer.
	 *
	 */
	{
		char inbuf[512];
		char outbuf[512];
		char *ip;
		int j;

		// Build bracketed AI string with exactly MAX_AIS (64) AIs
		ip = inbuf;
		for (j = 0; j < MAX_AIS; j++) {
			*ip++ = '('; *ip++ = '9'; *ip++ = '9'; *ip++ = ')';
			*ip++ = 'A' + (char)(j / 26);
			*ip++ = 'A' + (char)(j % 26);
		}
		*ip = '\0';

		ctx->numAIs = 0;
		ctx->numSortedAIs = 0;
		TEST_CHECK(gs1_parseAIdata(ctx, inbuf, strlen(inbuf), outbuf, sizeof(outbuf)-1));	// Exactly 64 AIs

		// One more AI pushes over the limit
		*ip++ = '('; *ip++ = '9'; *ip++ = '9'; *ip++ = ')';
		*ip++ = 'Z'; *ip++ = 'Z';
		*ip = '\0';

		ctx->numAIs = 0;
		ctx->numSortedAIs = 0;
		TEST_CHECK(!gs1_parseAIdata(ctx, inbuf, strlen(inbuf), outbuf, sizeof(outbuf)-1));	// 65 AIs, too many
		TEST_CHECK(ctx->err == gs1_encoder_eTOO_MANY_AIS);
	}

	// Parse must honour the supplied capacity, not MAX_DATA
	{
		char buf[64];
		size_t k, clobbered = 0;

		memset(buf, '#', sizeof(buf));			// Canary beyond the cap
		ctx->numAIs = 0;
		ctx->numSortedAIs = 0;
		TEST_CHECK(!gs1_parseAIdata(ctx, "(99)ABCDEFGHIJ", strlen("(99)ABCDEFGHIJ"), buf, 5));	// Output exceeds cap
		TEST_CHECK(ctx->err == gs1_encoder_eDATA_TOO_LONG);
		for (k = 6; k < sizeof(buf); k++)
			if (buf[k] != '#') clobbered++;
		TEST_CHECK(clobbered == 0);			// Nothing written past the cap
	}


	gs1_encoder_free(ctx);

#undef test_parseAIdata

}


static void test_linters(gs1_encoder* const ctx, const char* const aiData, gs1_lint_err_t expect) {

	char out[256];
	char casename[256];

	strcpy(casename, aiData);
	TEST_CASE(casename);

	ctx->numAIs = 0;
	ctx->numSortedAIs = 0;
	TEST_CHECK(gs1_parseAIdata(ctx, aiData, strlen(aiData), out, sizeof(out)-1) || ctx->linterErr != GS1_LINTER_OK);
	gs1_sortAIs(ctx);
	TEST_MSG("Parse failed for non-linter reasons. Err: %s", ctx->errMsg);

	TEST_CHECK(ctx->linterErr == expect);
	TEST_MSG("Got: %d; Expected: %d", ctx->linterErr, expect);

}

void test_ai_linters(void) {

	size_t i;

	struct linter_test_s {
		char *aiData;
		gs1_lint_err_t linterErr;
	};

	/*
	 *  The linter functions are fully exercised by their own test
	 *  framework. Here we just trigger each linter errors using a real
	 *  AI.
	 *
	 */
	static const struct linter_test_s tests[] = {
		{ "(00)123456789012345675",				GS1_LINTER_OK },
		{ "(00)A23456789012345675",				GS1_LINTER_NON_DIGIT_CHARACTER },
		{ "(10) ",						GS1_LINTER_INVALID_CSET82_CHARACTER },
		{ "(8010)123456_",					GS1_LINTER_INVALID_CSET39_CHARACTER },
		{ "(8030)ABC:123",					GS1_LINTER_INVALID_CSET64_CHARACTER },
		{ "(8030)12=",						GS1_LINTER_INVALID_CSET64_PADDING },
		{ "(8030)12345",					GS1_LINTER_INVALID_CSET64_LENGTH },
		{ "(8030)123=",						GS1_LINTER_INVALID_CSET64_ENCODING },
		{ "(8030)12w=",						GS1_LINTER_OK },
		{ "(00)123456789012345670",				GS1_LINTER_INCORRECT_CHECK_DIGIT },
		{ "(00)123456789012345675",				GS1_LINTER_OK },
//		GS1_LINTER_TOO_SHORT_FOR_CHECK_DIGIT			No variable-length csum components at present
		{ "(8013)123456ABXX",					GS1_LINTER_INCORRECT_CHECK_PAIR },
		{ "(8013)A",						GS1_LINTER_TOO_SHORT_FOR_CHECK_PAIR },
//		GS1_LINTER_TOO_LONG_FOR_CHECK_PAIR_IMPLEMENTATION	Parse-time length check prevent this
//		GS1_LINTER_GCP_DATASOURCE_OFFLINE			Not possible to trigger with default implementation
		{ "(401)123",						GS1_LINTER_TOO_SHORT_FOR_GCP },
		{ "(7023)12A4",						GS1_LINTER_INVALID_GCP_PREFIX },
//		GS1_LINTER_IMPORTER_IDX_MUST_BE_ONE_CHARACTER		Parse-time length checks prevent this
		{ "(7040)1AB=",						GS1_LINTER_INVALID_IMPORT_IDX_CHARACTER },
		{ "(8001)12340000012311",				GS1_LINTER_ILLEGAL_ZERO_VALUE },
		{ "(8003)112345678901281234567890123456",		GS1_LINTER_NOT_ZERO },
		{ "(8011)023456789012",					GS1_LINTER_ILLEGAL_ZERO_PREFIX },
		{ "(4321)2",						GS1_LINTER_NOT_ZERO_OR_ONE },
		{ "(8001)12341234512321",				GS1_LINTER_INVALID_WINDING_DIRECTION },
		{ "(426)987",						GS1_LINTER_NOT_ISO3166 },
		{ "(7030)987ABC",					GS1_LINTER_NOT_ISO3166_OR_999 },
		{ "(4307)AA",						GS1_LINTER_NOT_ISO3166_ALPHA2 },
		{ "(3910)9870",						GS1_LINTER_NOT_ISO4217 },
		{ "(8007)FR1234",					GS1_LINTER_IBAN_TOO_SHORT },
		{ "(8007)FR12_45678901234",				GS1_LINTER_INVALID_IBAN_CHARACTER },
		{ "(8007)AB12345678901234",				GS1_LINTER_ILLEGAL_IBAN_COUNTRY_CODE },
		{ "(8007)FR12345678901234",				GS1_LINTER_INCORRECT_IBAN_CHECKSUM },
//		GS1_LINTER_DATE_TOO_SHORT				Parse-time length checks prevent this
//		GS1_LINTER_DATE_TOO_LONG				Parse-time length checks prevent this
//		GS1_LINTER_DATE_WITH_HOUR_TOO_SHORT			Parse-time length checks prevent this
//		GS1_LINTER_DATE_WITH_HOUR_TOO_LONG			Parse-time length checks prevent this
//		GS1_LINTER_HOUR_WITH_MINUTE_TOO_SHORT			Parse-time length checks prevent this
//		GS1_LINTER_HOUR_WITH_MINUTE_TOO_LONG			Parse-time length checks prevent this
//		GS1_LINTER_HOUR_TOO_SHORT				Parse-time length checks prevent this
//		GS1_LINTER_HOUR_TOO_LONG				Parse-time length checks prevent this
//		GS1_LINTER_MINUTE_TOO_SHORT				Parse-time length checks prevent this
//		GS1_LINTER_MINUTE_TOO_LONG				Parse-time length checks prevent this
//		GS1_LINTER_SECOND_TOO_SHORT				Parse-time length checks prevent this
//		GS1_LINTER_SECOND_TOO_LONG				Parse-time length checks prevent this
		{ "(4326)201300",					GS1_LINTER_ILLEGAL_MONTH },
		{ "(4326)201200",					GS1_LINTER_ILLEGAL_DAY },
		{ "(4324)2012252400",					GS1_LINTER_ILLEGAL_HOUR },
		{ "(4324)2012252360",					GS1_LINTER_ILLEGAL_MINUTE },
		{ "(8008)201225230060",					GS1_LINTER_ILLEGAL_SECOND },
//		GS1_LINTER_INVALID_LENGTH_FOR_PIECE_OF_TOTAL		Parse-time length checks prevent this
		{ "(8026)123456789012310099",				GS1_LINTER_ZERO_PIECE_NUMBER },
		{ "(8026)123456789012310100",				GS1_LINTER_ZERO_TOTAL_PIECES },
		{ "(8026)123456789012310302",				GS1_LINTER_PIECE_NUMBER_EXCEEDS_TOTAL },
		{ "(4300)ABC%0g",					GS1_LINTER_INVALID_PERCENT_SEQUENCE },
//		GS1_LINTER_COUPON_MISSING_FORMAT_CODE			Parse-time length checks prevent this
		{ "(8112)201234561234560123456",			GS1_LINTER_COUPON_INVALID_FORMAT_CODE },
		{ "(8112)0",						GS1_LINTER_COUPON_MISSING_FUNDER_VLI },
		{ "(8112)07",						GS1_LINTER_COUPON_INVALID_FUNDER_LENGTH },
		{ "(8112)01123456",					GS1_LINTER_COUPON_TRUNCATED_FUNDER },
		{ "(8112)00123456",					GS1_LINTER_COUPON_TRUNCATED_OFFER_CODE },
		{ "(8112)00123456123456",				GS1_LINTER_COUPON_MISSING_SERIAL_NUMBER_VLI },
		{ "(8112)001234561234560",				GS1_LINTER_COUPON_TRUNCATED_SERIAL_NUMBER },
//		GS1_LINTER_COUPON_MISSING_GCP_VLI			Parse-time length checks prevent this
		{ "(8110)71234567890123",				GS1_LINTER_COUPON_INVALID_GCP_LENGTH },
		{ "(8110)012345",					GS1_LINTER_COUPON_TRUNCATED_GCP },
		{ "(8110)0123456123456",				GS1_LINTER_COUPON_MISSING_SAVE_VALUE_VLI },
		{ "(8110)01234561234560",				GS1_LINTER_COUPON_INVALID_SAVE_VALUE_LENGTH },
		{ "(8110)01234561234561",				GS1_LINTER_COUPON_TRUNCATED_SAVE_VALUE },
		{ "(8110)012345612345611",				GS1_LINTER_COUPON_MISSING_1ST_PURCHASE_REQUIREMENT_VLI },
		{ "(8110)0123456123456116123456",			GS1_LINTER_COUPON_INVALID_1ST_PURCHASE_REQUIREMENT_LENGTH },
		{ "(8110)0123456123456111",				GS1_LINTER_COUPON_TRUNCATED_1ST_PURCHASE_REQUIREMENT },
		{ "(8110)01234561234561111",				GS1_LINTER_COUPON_MISSING_1ST_PURCHASE_REQUIREMENT_CODE },
		{ "(8110)012345612345611115",				GS1_LINTER_COUPON_INVALID_1ST_PURCHASE_REQUIREMENT_CODE },
		{ "(8110)012345612345611119",				GS1_LINTER_COUPON_TRUNCATED_1ST_PURCHASE_FAMILY_CODE },
		{ "(8110)0123456123456111101231",			GS1_LINTER_COUPON_MISSING_ADDITIONAL_PURCHASE_RULES_CODE },
		{ "(8110)01234561234561111012314",			GS1_LINTER_COUPON_INVALID_ADDITIONAL_PURCHASE_RULES_CODE },
		{ "(8110)01234561234561111012310",			GS1_LINTER_COUPON_MISSING_2ND_PURCHASE_REQUIREMENT_VLI },
		{ "(8110)012345612345611110123106123456",		GS1_LINTER_COUPON_INVALID_2ND_PURCHASE_REQUIREMENT_LENGTH },
		{ "(8110)012345612345611110123101",			GS1_LINTER_COUPON_TRUNCATED_2ND_PURCHASE_REQUIREMENT },
		{ "(8110)0123456123456111101231011",			GS1_LINTER_COUPON_MISSING_2ND_PURCHASE_REQUIREMENT_CODE },
		{ "(8110)01234561234561111012310115",			GS1_LINTER_COUPON_INVALID_2ND_PURCHASE_REQUIREMENT_CODE },
		{ "(8110)01234561234561111012310119",			GS1_LINTER_COUPON_TRUNCATED_2ND_PURCHASE_FAMILY_CODE },
		{ "(8110)01234561234561111012310110123",		GS1_LINTER_COUPON_MISSING_2ND_PURCHASE_GCP_VLI },
		{ "(8110)0123456123456111101231011012371234567890123",	GS1_LINTER_COUPON_INVALID_2ND_PURCHASE_GCP_LENGTH },
		{ "(8110)012345612345611110123101101230",		GS1_LINTER_COUPON_TRUNCATED_2ND_PURCHASE_GCP },
		{ "(8110)0123456123456111101232",			GS1_LINTER_COUPON_MISSING_3RD_PURCHASE_REQUIREMENT_VLI },
		{ "(8110)01234561234561111012320",			GS1_LINTER_COUPON_INVALID_3RD_PURCHASE_REQUIREMENT_LENGTH },
		{ "(8110)01234561234561111012321",			GS1_LINTER_COUPON_TRUNCATED_3RD_PURCHASE_REQUIREMENT },
		{ "(8110)012345612345611110123211",			GS1_LINTER_COUPON_MISSING_3RD_PURCHASE_REQUIREMENT_CODE },
		{ "(8110)0123456123456111101232115",			GS1_LINTER_COUPON_INVALID_3RD_PURCHASE_REQUIREMENT_CODE },
		{ "(8110)0123456123456111101232110",			GS1_LINTER_COUPON_TRUNCATED_3RD_PURCHASE_FAMILY_CODE },
		{ "(8110)0123456123456111101232110123",			GS1_LINTER_COUPON_MISSING_3RD_PURCHASE_GCP_VLI },
		{ "(8110)012345612345611110123211012371234567890123",	GS1_LINTER_COUPON_INVALID_3RD_PURCHASE_GCP_LENGTH },
		{ "(8110)01234561234561111012321101230",		GS1_LINTER_COUPON_TRUNCATED_3RD_PURCHASE_GCP },
		{ "(8110)0123456123456111101233",			GS1_LINTER_COUPON_TOO_SHORT_FOR_EXPIRATION_DATE },
		{ "(8110)0123456123456111101233200010",			GS1_LINTER_COUPON_INVALID_EXIPIRATION_DATE },
		{ "(8110)0123456123456111101234",			GS1_LINTER_COUPON_TOO_SHORT_FOR_START_DATE },
		{ "(8110)0123456123456111101234200010",			GS1_LINTER_COUPON_INVALID_START_DATE },
		{ "(8110)01234561234561111012335006064500607",		GS1_LINTER_COUPON_EXPIRATION_BEFORE_START },
		{ "(8110)0123456123456111101236",			GS1_LINTER_COUPON_MISSING_RETAILER_GCP_OR_GLN_VLI },
		{ "(8110)01234561234561111012360",			GS1_LINTER_COUPON_INVALID_RETAILER_GCP_OR_GLN_LENGTH },
		{ "(8110)01234561234561111012361",			GS1_LINTER_COUPON_TRUNCATED_RETAILER_GCP_OR_GLN },
		{ "(8110)0123456123456111101239",			GS1_LINTER_COUPON_MISSING_SAVE_VALUE_CODE },
		{ "(8110)01234561234561111012393",			GS1_LINTER_COUPON_INVALID_SAVE_VALUE_CODE },
		{ "(8110)01234561234561111012390",			GS1_LINTER_COUPON_MISSING_SAVE_VALUE_APPLIES_TO_ITEM },
		{ "(8110)012345612345611110123903",			GS1_LINTER_COUPON_INVALID_SAVE_VALUE_APPLIES_TO_ITEM },
		{ "(8110)012345612345611110123900",			GS1_LINTER_COUPON_MISSING_STORE_COUPON_FLAG },
		{ "(8110)0123456123456111101239000",			GS1_LINTER_COUPON_MISSING_DONT_MULTIPLY_FLAG },
		{ "(8110)01234561234561111012390002",			GS1_LINTER_COUPON_INVALID_DONT_MULTIPLY_FLAG },
		{ "(8110)012345612345611110123900000",			GS1_LINTER_COUPON_EXCESS_DATA },
//		GS1_LINTER_LATLONG_INVALID_LENGTH			Parse-time length checks prevent this
		{ "(4309)18000000010000000000",				GS1_LINTER_INVALID_LATITUDE },
		{ "(4309)00000000003600000001",				GS1_LINTER_INVALID_LONGITUDE },
		{ "(4309)42949672960000000000",				GS1_LINTER_INVALID_LATITUDE },	// Wraps to 0 in 32 bits
		{ "(4309)00000000009999999999",				GS1_LINTER_INVALID_LONGITUDE },	// Wraps into range in 32 bits
		{ "(4330)000000X",					GS1_LINTER_NOT_HYPHEN },
		{ "(7252)5",						GS1_LINTER_INVALID_BIOLOGICAL_SEX_CODE },
		{ "(7258)111",						GS1_LINTER_POSITION_IN_SEQUENCE_MALFORMED },
		{ "(7258)0/3",						GS1_LINTER_ILLEGAL_ZERO_PREFIX },
		{ "(7258)2/1",						GS1_LINTER_POSITION_EXCEEDS_END },

		// Multiple AIs
		{ "(01)95012345678903(3103)000123",			GS1_LINTER_OK },
		{ "(01)95012345678902(3103)000123",			GS1_LINTER_INCORRECT_CHECK_DIGIT },
		{ "(01)95012345678903(11)131313",			GS1_LINTER_ILLEGAL_MONTH },
	};

	gs1_encoder* ctx;
	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

	for (i = 0; i < SIZEOF_ARRAY(tests); i++)
		test_linters(ctx, tests[i].aiData, tests[i].linterErr);

	gs1_encoder_free(ctx);

}


static void do_test_errMarkup(gs1_encoder* const ctx, const char* const file, const int line, const char* const aiData, const char* const expect, const gs1_lint_err_t expect_linterr) {

	char casename[256];

	snprintf(casename, sizeof(casename), "%s:%d: %s", file, line, aiData);
	TEST_CASE(casename);

	TEST_CHECK(gs1_encoder_setAIdataStr(ctx, aiData) == false);	// Linter error expected
	TEST_CHECK(ctx->err == gs1_encoder_eAI_LINTER_ERROR && ctx->linterErr == expect_linterr);
	TEST_MSG("Expected linterErr: %d; Got err: %d; linterErr: %d", expect_linterr, ctx->err, ctx->linterErr);
	TEST_CHECK(strcmp(gs1_encoder_getErrMarkup(ctx), expect) == 0);
	TEST_MSG("Given: %s; Got: '%s'; Expected: '%s'", aiData, gs1_encoder_getErrMarkup(ctx), expect);

}

void test_ai_errMarkup(void) {

	gs1_encoder* ctx;
	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

	gs1_encoder_setValidationEnabled(ctx, gs1_encoder_vREQUISITE_AIS, false);

#define test_errMarkup(d, e, le) do {				\
	do_test_errMarkup(ctx, __FILE__, __LINE__, d, e, le);	\
} while (0)

	// AI 8001 = N4 N5 N3 N1 N1; 'X' is valid CSET 82 but not a digit.
	// Error in the first component: the "after" segment is correct.
	test_errMarkup("(8001)1X345678901234", "(8001)1|X|34", GS1_LINTER_NON_DIGIT_CHARACTER);

	// Error in a later component: the "after" segment must retain the
	// trailing data of that component.
	test_errMarkup("(8001)12341X34567890", "(8001)12341|X|345", GS1_LINTER_NON_DIGIT_CHARACTER);

#undef test_errMarkup

	gs1_encoder_free(ctx);

}

static void do_test_processAIdata(gs1_encoder* const ctx, const char* const file, const int line, const gs1_encoder_err_t expect_err, const char* const dataStr) {

	const bool should_succeed = expect_err == gs1_encoder_eNO_ERROR;
	char casename[256];

	snprintf(casename, sizeof(casename), "%s:%d: %s", file, line, dataStr);
	TEST_CASE(casename);

	// Process and extract AIs
	TEST_CHECK(gs1_processAIdata(ctx, dataStr, true) ^ (!should_succeed));
	TEST_MSG("%s", ctx->errMsg);
	TEST_CHECK(ctx->err == expect_err);
	TEST_MSG("Given: %s; Expected err: %d; Got err: %d (%s)", dataStr, expect_err, ctx->err, ctx->errMsg);

}

void test_ai_processAIdata(void) {

	gs1_encoder* ctx;
	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

#define test_processAIdata(err, d) do {						\
	do_test_processAIdata(ctx, __FILE__, __LINE__, gs1_encoder_e##err, d);	\
} while (0)

	test_processAIdata(MISSING_FNC1_IN_FIRST_POSITION, "");			// No FNC1 in first position
	test_processAIdata(MISSING_FNC1_IN_FIRST_POSITION, "991234");		// No FNC1 in first position
	test_processAIdata(AI_DATA_EMPTY, "^");					// FNC1 in first but no AIs
	test_processAIdata(NO_AI_FOR_PREFIX, "^891234");			// No such AI

	test_processAIdata(OK, "^991234");

	test_processAIdata(AI_LINTER_ERROR, "^99~ABC");				// Bad CSET82 character
	test_processAIdata(AI_LINTER_ERROR, "^99ABC~");				// Bad CSET82 character

	test_processAIdata(OK, "^0112345678901231");				// N14, no FNC1 required
	test_processAIdata(AI_LINTER_ERROR, "^01A2345678901231");		// Bad numeric character
	test_processAIdata(AI_LINTER_ERROR, "^011234567890123A");		// Bad numeric character
	test_processAIdata(AI_LINTER_ERROR, "^0112345678901234");		// Incorrect check digit (csum linter)
	test_processAIdata(AI_DATA_HAS_INCORRECT_LENGTH, "^011234567890123");	// Too short
	test_processAIdata(NO_AI_FOR_PREFIX, "^01123456789012312");		// No such AI (2). Can't be "too long" since FNC1 not required

	test_processAIdata(OK, "^0112345678901231^");				// Tolerate superfluous FNC1
	test_processAIdata(AI_DATA_HAS_INCORRECT_LENGTH, "^011234567890123^");	// Short, with superfluous FNC1
	test_processAIdata(AI_LINTER_ERROR, "^01123456789012345^");		// Long, with superfluous FNC1 (no following AIs)
	test_processAIdata(AI_LINTER_ERROR, "^01123456789012345^991234");	// Long, with superfluous FNC1 and meaningless AI (5^..)

	test_processAIdata(OK, "^0112345678901231991234");			// Fixed-length, run into next AI (01)...(99)...
	test_processAIdata(OK, "^0112345678901231^991234");			// Tolerate superfluous FNC1

	test_processAIdata(OK, "^2421");					// N1..6; FNC1 required
	test_processAIdata(OK, "^24212");
	test_processAIdata(OK, "^242123");
	test_processAIdata(OK, "^2421234");
	test_processAIdata(OK, "^24212345");
	test_processAIdata(OK, "^242123456");
	test_processAIdata(OK, "^242123456^10ABC123");				// Limit, then following AI
	test_processAIdata(OK, "^242123456^");					// Tolerant of FNC1 at end of data
	test_processAIdata(AI_DATA_IS_TOO_LONG, "^2421234567");			// Data too long

	test_processAIdata(OK, "^81111234");					// N4; FNC1 required
	test_processAIdata(AI_DATA_HAS_INCORRECT_LENGTH, "^8111123");		// Too short
	test_processAIdata(AI_DATA_IS_TOO_LONG, "^811112345");			// Too long
	test_processAIdata(OK, "^81111234^10ABC123");				// Followed by another AI

	test_processAIdata(OK, "^800112341234512398");							// N4-5-3-1-1; FNC1 required
	test_processAIdata(AI_DATA_HAS_INCORRECT_LENGTH, "^80011234123451239");				// Too short
	test_processAIdata(AI_DATA_IS_TOO_LONG, "^8001123412345123981");				// Too long
	test_processAIdata(OK, "^800112341234512398^0112345678901231");
	test_processAIdata(AI_DATA_HAS_INCORRECT_LENGTH, "^80011234123451239^0112345678901231");	// Too short
	test_processAIdata(AI_DATA_IS_TOO_LONG, "^8001123412345123981^01123456789012312");		// Too long

	test_processAIdata(OK, "^7007211225211231");				// N6 [N6]; FNC1 required
	test_processAIdata(OK, "^7007211225");					// No optional component
	test_processAIdata(AI_DATA_HAS_INCORRECT_LENGTH, "^70072112252");	// Incorrect length
	test_processAIdata(AI_DATA_HAS_INCORRECT_LENGTH, "^700721122521");	// Incorrect length
	test_processAIdata(AI_DATA_HAS_INCORRECT_LENGTH, "^7007211225211");	// Incorrect length
	test_processAIdata(AI_DATA_HAS_INCORRECT_LENGTH, "^70072112252112");	// Incorrect length
	test_processAIdata(AI_DATA_HAS_INCORRECT_LENGTH, "^700721122521123");	// Incorrect length
	test_processAIdata(AI_DATA_IS_TOO_LONG, "^70072112252212311");		// Too long

	test_processAIdata(OK, "^800302112345678900ABC");					// N1 N13,csum X0..16; FNC1 required
	test_processAIdata(AI_LINTER_ERROR, "^800302112345678901ABC");				// Bad check digit on N13 component
	test_processAIdata(OK, "^800302112345678900");						// Empty final component
	test_processAIdata(OK, "^800302112345678900^10ABC123");					// Empty final component and following AI
	test_processAIdata(OK, "^800302112345678900ABCDEFGHIJKLMNOP");				// Empty final component and following AI
	test_processAIdata(AI_DATA_IS_TOO_LONG, "^800302112345678900ABCDEFGHIJKLMNOPQ");	// Empty final component and following AI

	test_processAIdata(OK, "^7230121234567890123456789012345678");				// X2 X1..28; FNC1 required
	test_processAIdata(AI_DATA_IS_TOO_LONG, "^72301212345678901234567890123456789");	// Too long
	test_processAIdata(OK, "^7230123");							// Shortest
	test_processAIdata(AI_DATA_HAS_INCORRECT_LENGTH, "^723012");				// Too short

	test_processAIdata(OK, "^235ABC");						// X..28; FNC1 required
	test_processAIdata(OK, "^235ABCDEFGHIJKLMNOPQRSTUVWXYZ12");			// X..28 at max
	test_processAIdata(AI_DATA_IS_TOO_LONG, "^235ABCDEFGHIJKLMNOPQRSTUVWXYZ123");	// Over max
	test_processAIdata(OK, "^0112345678901231235XYZ");				// (01) NO_FNC1 -> no ^ before 235
	test_processAIdata(OK, "^0112345678901231235XYZ^10BATCH");			// (235) DO_FNC1 -> ^ before next AI

	test_processAIdata(AI_DATA_IS_EMPTY, "^423");				// List of 3-digit ISO-3166 codes
	test_processAIdata(AI_DATA_HAS_INCORRECT_LENGTH, "^4235");
	test_processAIdata(AI_DATA_HAS_INCORRECT_LENGTH, "^42352");
	test_processAIdata(OK, "^423528");
	test_processAIdata(AI_DATA_HAS_INCORRECT_LENGTH, "^4235285");
	test_processAIdata(AI_DATA_HAS_INCORRECT_LENGTH, "^42352852");
	test_processAIdata(OK, "^423528528");
	test_processAIdata(AI_DATA_HAS_INCORRECT_LENGTH, "^4235285285");
	test_processAIdata(AI_DATA_HAS_INCORRECT_LENGTH, "^42352852852");
	test_processAIdata(OK, "^423528528528");
	test_processAIdata(AI_DATA_HAS_INCORRECT_LENGTH, "^4235285285285");
	test_processAIdata(AI_DATA_HAS_INCORRECT_LENGTH, "^42352852852852");
	test_processAIdata(OK, "^423528528528528");
	test_processAIdata(AI_DATA_HAS_INCORRECT_LENGTH, "^4235285285285285");
	test_processAIdata(AI_DATA_HAS_INCORRECT_LENGTH, "^42352852852852852");
	test_processAIdata(OK, "^423528528528528528");
	test_processAIdata(AI_DATA_IS_TOO_LONG, "^4235285285285285285");	// Too long


	/*
	 *  MAX_AI_VALUE_LEN boundary: AI (99) accepts X..90
	 *
	 */
	{
		char buf[256];
		int j;

		ctx->numAIs = 0;
		ctx->numSortedAIs = 0;

		memcpy(buf, "^99", 3);
		for (j = 0; j < 90; j++)
			buf[3 + j] = 'A';
		buf[93] = '\0';
		test_processAIdata(OK, buf);				// Exactly 90 chars

		ctx->numAIs = 0;
		ctx->numSortedAIs = 0;

		buf[94] = '\0';
		buf[93] = 'A';
		test_processAIdata(AI_DATA_IS_TOO_LONG, buf);		// 91 chars, too long
	}


	/*
	 *  MAX_AIS boundary: 64 AIs using (99) with identical values
	 *
	 *  Each AI is "99XX^" (FNC1 separated) except the last.
	 *
	 */
	{
		// 65 AIs * "^99XY" = 325 + null
		char buf[512];
		char *p;
		int j;

		ctx->numAIs = 0;
		ctx->numSortedAIs = 0;

		// Build string with exactly MAX_AIS (64) variable-length AIs
		p = buf;
		*p++ = '^';
		for (j = 0; j < MAX_AIS; j++) {
			if (j > 0)
				*p++ = '^';	// FNC1 separator
			*p++ = '9'; *p++ = '9';
			*p++ = 'X'; *p++ = 'Y';
		}
		*p = '\0';
		test_processAIdata(OK, buf);				// Exactly 64 AIs

		ctx->numAIs = 0;
		ctx->numSortedAIs = 0;

		// One more AI pushes over the limit
		*p++ = '^';
		*p++ = '9'; *p++ = '9'; *p++ = 'X'; *p++ = 'Y';
		*p = '\0';
		test_processAIdata(TOO_MANY_AIS, buf);			// 65 AIs, too many
	}


	// Unlike parsed data input, we cannot vivify unknown AIs when
	// extracting AI data from a raw string
	gs1_encoder_setPermitUnknownAIs(ctx, true);
	test_processAIdata(NO_AI_FOR_PREFIX, "^891234");

#undef test_processAIdata

	gs1_encoder_free(ctx);

}

static void do_test_validateAIs(gs1_encoder* const ctx, const char* const file, const int line, const gs1_encoder_err_t expect_err, gs1_encoder_validation_func_t fn, const char* const aiData) {

	const bool should_succeed = expect_err == gs1_encoder_eNO_ERROR;
	bool ret;
	char out[256];
	char casename[256];

	snprintf(casename, sizeof(casename), "%s:%d: %s", file, line, aiData);
	TEST_CASE(casename);

	ctx->numAIs = 0;
	ctx->numSortedAIs = 0;
	TEST_CHECK((ret = gs1_parseAIdata(ctx, aiData, strlen(aiData), out, sizeof(out)-1)) == true);
	TEST_MSG("Parse failed for non-pair validation reasons. Err: %s", ctx->errMsg);
	if (!ret)
		return;

	gs1_sortAIs(ctx);

	if (!should_succeed) {
		TEST_CHECK(!fn(ctx));
		TEST_CHECK(ctx->err == expect_err);
		TEST_MSG("Given: %s; Expected err: %d; Got err: %d (%s)", aiData, expect_err, ctx->err, ctx->errMsg);
		return;
	}

	TEST_CHECK(fn(ctx));
	TEST_MSG("Expected success. Got: %s", ctx->errMsg);

}

#ifndef EXCLUDE_SYNTAX_DICTIONARY_LOADER

void test_ai_predefinedLength(void) {

	const char* const path = "test-ai-predefined.txt";
	FILE* fp;
	gs1_encoder* ctx;
	gs1_encoder_init_opts_t opts = { .struct_size = sizeof(opts), .syntaxDictionary = path };
	size_t i;

	// Section 1: formula correctness across input/output paths with a dict
	// spec wide enough (N..20) to accommodate every formula output (2..20)
	fp = fopen(path, "wb");
	TEST_ASSERT(fp != NULL);
	if (!fp) return;
	fputs("10  X..20  # BATCH\n23  *  N..20  # APP-23\n", fp);
	fclose(fp);
	TEST_ASSERT((ctx = gs1_encoder_init_ex(NULL, &opts)) != NULL);
	if (ctx) {

		{
		struct { int n; const char* v23; } cases[] = {
			{ 0, "00"                   },
			{ 1, "1234"                 },
			{ 5, "567890123456"         },
			{ 9, "91234567890123456789" },
		};

		for (i = 0; i < sizeof(cases)/sizeof(*cases); i++) {

			char in_bracketed[64], in_raw[64], in_scan[64], expected[64];

			snprintf(expected, sizeof(expected), "(23)%s(10)ABC", cases[i].v23);

			// Input: bracketed AI element string
			snprintf(in_bracketed, sizeof(in_bracketed), "(23)%s(10)ABC", cases[i].v23);
			TEST_CHECK(gs1_encoder_setAIdataStr(ctx, in_bracketed));
			TEST_MSG("setAIdataStr failed for n=%d: %s", cases[i].n, ctx->errMsg);
			TEST_CHECK(strcmp(gs1_encoder_getAIdataStr(ctx), expected) == 0);
			TEST_MSG("n=%d: got=%s expected=%s", cases[i].n, gs1_encoder_getAIdataStr(ctx), expected);

			// Input: raw GS1 element string (NO_FNC1 => no ^ between 23 and 10)
			snprintf(in_raw, sizeof(in_raw), "^23%s10ABC", cases[i].v23);
			TEST_CHECK(gs1_encoder_setDataStr(ctx, in_raw));
			TEST_MSG("setDataStr failed for n=%d: %s", cases[i].n, ctx->errMsg);
			TEST_CHECK(strcmp(gs1_encoder_getAIdataStr(ctx), expected) == 0);

			// Input: scan data with the GS1-128 symbology identifier
			snprintf(in_scan, sizeof(in_scan), "]C123%s10ABC", cases[i].v23);
			TEST_CHECK(gs1_encoder_setScanData(ctx, in_scan));
			TEST_MSG("setScanData ]C1 failed for n=%d: %s", cases[i].n, ctx->errMsg);
			TEST_CHECK(strcmp(gs1_encoder_getAIdataStr(ctx), expected) == 0);

			// Input: scan data with the DataBar Expanded symbology identifier
			snprintf(in_scan, sizeof(in_scan), "]e023%s10ABC", cases[i].v23);
			TEST_CHECK(gs1_encoder_setScanData(ctx, in_scan));
			TEST_MSG("setScanData ]e0 failed for n=%d: %s", cases[i].n, ctx->errMsg);
			TEST_CHECK(strcmp(gs1_encoder_getAIdataStr(ctx), expected) == 0);

		}
		}

		// Output round-trip for one representative case
		TEST_ASSERT(gs1_encoder_setAIdataStr(ctx, "(23)567890123456(10)ABC"));

		TEST_CHECK(strcmp(gs1_encoder_getAIdataStr(ctx), "(23)567890123456(10)ABC") == 0);
		TEST_CHECK(strcmp(gs1_encoder_getDataStr(ctx),   "^2356789012345610ABC")    == 0);

		{
			char** hri;
			int n = gs1_encoder_getHRI(ctx, &hri);
			TEST_CHECK(n == 2);
			if (n == 2) {
				TEST_CHECK(strcmp(hri[0], "(23) 567890123456") == 0);
				TEST_CHECK(strcmp(hri[1], "(10) ABC")          == 0);
			}
		}

		gs1_encoder_setSym(ctx, gs1_encoder_sGS1_128_CCA);
		TEST_CHECK(strcmp(gs1_encoder_getScanData(ctx), "]C12356789012345610ABC") == 0);

		gs1_encoder_free(ctx);
	}

	// Section 2: the entry's declared min/max remain authoritative — the
	// formula picks a length within them; out-of-range data is rejected

	// (23) variable up to 10: formula outputs ≤ 10 fit; > 10 rejected by the
	// bracketed-input length pre-check before the formula is consulted
	fp = fopen(path, "wb");
	TEST_ASSERT(fp != NULL);
	if (!fp) return;
	fputs("10  X..20  # BATCH\n23  *  N..10  # APP-23\n", fp);
	fclose(fp);
	TEST_ASSERT((ctx = gs1_encoder_init_ex(NULL, &opts)) != NULL);
	if (ctx) {
		TEST_CHECK( gs1_encoder_setAIdataStr(ctx, "(23)4567890123(10)A"));	// n=4, formula=10 == max
		TEST_CHECK(!gs1_encoder_setAIdataStr(ctx, "(23)567890123456(10)A"));	// n=5, formula=12 > max
		TEST_CHECK(ctx->err == gs1_encoder_eAI_VALUE_IS_TOO_LONG);
		gs1_encoder_free(ctx);
	}

	// (23) fixed N4: bracketed value MUST be exactly 4 regardless of formula's n
	fp = fopen(path, "wb");
	TEST_ASSERT(fp != NULL);
	if (!fp) return;
	fputs("10  X..20  # BATCH\n23  *  N4  # APP-23\n", fp);
	fclose(fp);
	TEST_ASSERT((ctx = gs1_encoder_init_ex(NULL, &opts)) != NULL);
	if (ctx) {
		TEST_CHECK( gs1_encoder_setAIdataStr(ctx, "(23)1234(10)A"));		// 4 chars: fits N4
		TEST_CHECK(!gs1_encoder_setAIdataStr(ctx, "(23)123456(10)A"));		// 6 chars: too long for N4
		TEST_CHECK(ctx->err == gs1_encoder_eAI_VALUE_IS_TOO_LONG);
		gs1_encoder_free(ctx);
	}

	// Multi-component sum(max)=12: bracketed value of 12 chars fits
	fp = fopen(path, "wb");
	TEST_ASSERT(fp != NULL);
	if (!fp) return;
	fputs("10  X..20  # BATCH\n23  *  N2  N..10  # APP-23\n", fp);
	fclose(fp);
	TEST_ASSERT((ctx = gs1_encoder_init_ex(NULL, &opts)) != NULL);
	if (ctx) {
		TEST_CHECK( gs1_encoder_setAIdataStr(ctx, "(23)912345678901(10)A"));	// 12 chars matches sum(max)
		gs1_encoder_free(ctx);
	}

	// Range spanning (23): only (23) itself has the derived length
	fp = fopen(path, "wb");
	TEST_ASSERT(fp != NULL);
	if (!fp) return;
	fputs("10  X..20  # BATCH\n23-24  *  N..20  # APP\n", fp);
	fclose(fp);
	TEST_ASSERT((ctx = gs1_encoder_init_ex(NULL, &opts)) != NULL);
	if (ctx) {
		TEST_CHECK(gs1_encoder_setDataStr(ctx, "^23123110A"));			// n=1, formula=4
		TEST_CHECK(strcmp(gs1_encoder_getAIdataStr(ctx), "(23)1231(10)A") == 0);
		TEST_CHECK(gs1_encoder_setDataStr(ctx, "^241234567890123456789010A"));	// sum(max)=20
		TEST_CHECK(strcmp(gs1_encoder_getAIdataStr(ctx), "(24)12345678901234567890(10)A") == 0);
		TEST_CHECK(!gs1_encoder_setAIdataStr(ctx, "(23)1(10)123"));		// Formula=4, so would be read back as (23)1101 (23)
		TEST_CHECK(ctx->err == gs1_encoder_eAI_PARSE_FAILED);
		TEST_CHECK( gs1_encoder_setAIdataStr(ctx, "(10)A(23)1"));		// Short of the formula, but at the end
		gs1_encoder_setPermitUnknownAIs(ctx, true);
		TEST_CHECK(!gs1_encoder_setAIdataStr(ctx, "(23)0004(10)ABC"));		// Formula=2, so "04" would be an unknown AI
		TEST_CHECK(ctx->err == gs1_encoder_eAI_PARSE_FAILED);
		TEST_CHECK( gs1_encoder_setAIdataStr(ctx, "(23)00(041)X"));
		gs1_encoder_free(ctx);
	}

	remove(path);

}

#endif  /* EXCLUDE_SYNTAX_DICTIONARY_LOADER */

void test_ai_validateAIs(void) {

	gs1_encoder* ctx;
	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

#define test_validateAIs(err, f, d) do {					\
	do_test_validateAIs(ctx, __FILE__, __LINE__, gs1_encoder_e##err, f, d);	\
} while (0)

	gs1_encoder_setPermitUnknownAIs(ctx, true);
	assert(ctx);

	/*
	 * Test for repeated attributes
	 *
	 */
	test_validateAIs(OK, validateAIrepeats, "(400)ABC");
	test_validateAIs(OK, validateAIrepeats, "(400)ABC(400)ABC");
	test_validateAIs(OK, validateAIrepeats, "(400)ABC(99)DEF(400)ABC");
	test_validateAIs(OK, validateAIrepeats, "(99)ABC(400)XYZ(400)XYZ");
	test_validateAIs(INSTANCES_OF_AI_HAVE_DIFFERENT_VALUES, validateAIrepeats, "(400)ABC(400)AB");
	test_validateAIs(INSTANCES_OF_AI_HAVE_DIFFERENT_VALUES, validateAIrepeats, "(400)ABC(400)ABCD");
	test_validateAIs(INSTANCES_OF_AI_HAVE_DIFFERENT_VALUES, validateAIrepeats, "(400)ABC(400)ABC(400)XYZ");
	test_validateAIs(INSTANCES_OF_AI_HAVE_DIFFERENT_VALUES, validateAIrepeats, "(400)ABC(400)XYZ(400)ABC");
	test_validateAIs(INSTANCES_OF_AI_HAVE_DIFFERENT_VALUES, validateAIrepeats, "(400)ABC(400)XYZ(400)XYZ");
	test_validateAIs(INSTANCES_OF_AI_HAVE_DIFFERENT_VALUES, validateAIrepeats, "(400)ABC(99)DEF(400)XYZ");
	test_validateAIs(INSTANCES_OF_AI_HAVE_DIFFERENT_VALUES, validateAIrepeats, "(99)ABC(400)ABC(400)XYZ");
	test_validateAIs(OK, validateAIrepeats, "(89)ABC(89)ABC(89)ABC");
	test_validateAIs(INSTANCES_OF_AI_HAVE_DIFFERENT_VALUES, validateAIrepeats, "(89)ABC(89)ABC(89)XYZ");
	test_validateAIs(INSTANCES_OF_AI_HAVE_DIFFERENT_VALUES, validateAIrepeats, "(89)ABC(89)XYZ(89)ABC");
	test_validateAIs(INSTANCES_OF_AI_HAVE_DIFFERENT_VALUES, validateAIrepeats, "(89)ABC(89)XYZ(89)XYZ");
	test_validateAIs(INSTANCES_OF_AI_HAVE_DIFFERENT_VALUES, validateAIrepeats, "(89)ABC(89)AB(89)ABC");
	test_validateAIs(INSTANCES_OF_AI_HAVE_DIFFERENT_VALUES, validateAIrepeats, "(89)ABC(89)ABCD(89)ABC");
	test_validateAIs(OK, validateAIrepeats, "(041)X(0414)Y(041)X");
	test_validateAIs(INSTANCES_OF_AI_HAVE_DIFFERENT_VALUES, validateAIrepeats, "(041)X(0414)Y(041)Z");
	test_validateAIs(INSTANCES_OF_AI_HAVE_DIFFERENT_VALUES, validateAIrepeats, "(0414)Y(041)X(04)W(041)Z");


	/*
	 * "Ex" attribute
	 *
	 */
	test_validateAIs(INVALID_AI_PAIRS, validateAImutex, "(01)12345678901231(02)12345678901231");
	test_validateAIs(INVALID_AI_PAIRS, validateAImutex, "(99)ABC123(01)12345678901231(02)12345678901231");
	test_validateAIs(INVALID_AI_PAIRS, validateAImutex, "(01)12345678901231(99)ABC123(02)12345678901231");
	test_validateAIs(INVALID_AI_PAIRS, validateAImutex, "(01)12345678901231(02)12345678901231(99)ABC123");
	test_validateAIs(INVALID_AI_PAIRS, validateAImutex, "(01)12345678901231(255)5412345000150");
	test_validateAIs(INVALID_AI_PAIRS, validateAImutex, "(01)12345678901231(37)123");
	test_validateAIs(INVALID_AI_PAIRS, validateAImutex, "(21)ABC123(235)XYZ");
	test_validateAIs(INVALID_AI_PAIRS, validateAImutex, "(3940)1234(8111)9999");
	test_validateAIs(INVALID_AI_PAIRS, validateAImutex, "(3940)1234(3941)9999");	// Match by "394n", ignoring self
	test_validateAIs(INVALID_AI_PAIRS, validateAImutex, "(3955)123456(3929)123");	// Match by "392n"

	// Mutex between known and unknown AIs: (3333) ex=333n should conflict with unknown (3338)
	test_validateAIs(INVALID_AI_PAIRS, validateAImutex, "(3333)333333(3338)030333");
	test_validateAIs(INVALID_AI_PAIRS, validateAImutex, "(01)12345678901231(3333)333333(3338)030333");
	test_validateAIs(INVALID_AI_PAIRS, validateAImutex, "(3338)030333(3333)333333");
	test_validateAIs(INVALID_AI_PAIRS, validateAImutex, "(3300)000000(3333)333333(3338)030333");	// Extra 33xx AI shifts sort order


	/*
	 * "Req" attributes
	 *
	 */

	// (02) req=37; (37) req=02,8026
	test_validateAIs(REQUIRED_AIS_NOT_SATISFIED, validateAIrequisites, "(02)12345678901231");
	test_validateAIs(REQUIRED_AIS_NOT_SATISFIED, validateAIrequisites, "(02)12345678901231(37)123");
	test_validateAIs(REQUIRED_AIS_NOT_SATISFIED, validateAIrequisites, "(99)AAA(02)12345678901231(37)123");
	test_validateAIs(REQUIRED_AIS_NOT_SATISFIED, validateAIrequisites, "(02)12345678901231(99)AAA(37)123");
	test_validateAIs(REQUIRED_AIS_NOT_SATISFIED, validateAIrequisites, "(02)12345678901231(37)123(99)AAA");
	test_validateAIs(OK, validateAIrequisites, "(02)12345678901231(37)123(00)123456789012345675");
	test_validateAIs(OK, validateAIrequisites, "(91)XXX(02)12345678901231(92)YYY(37)123(93)ZZZ(00)123456789012345675");

	// (21) req=01,8006
	test_validateAIs(REQUIRED_AIS_NOT_SATISFIED, validateAIrequisites, "(21)ABC123");
	test_validateAIs(OK, validateAIrequisites, "(21)ABC123(01)12345678901231");
	test_validateAIs(OK, validateAIrequisites, "(21)ABC123(8006)123456789012310510");

	// (250) req=01,8006 req=21
	test_validateAIs(REQUIRED_AIS_NOT_SATISFIED, validateAIrequisites, "(01)12345678901231(250)ABC123");
	test_validateAIs(OK, validateAIrequisites, "(01)12345678901231(21)XYZ999(250)ABC123");

	// (392n) req=01 req=30,31nn,32nn,35nn,36nn
	test_validateAIs(REQUIRED_AIS_NOT_SATISFIED, validateAIrequisites, "(01)12345678901231(3925)12599");
	test_validateAIs(OK, validateAIrequisites, "(01)12345678901231(3925)12599(30)123");
	test_validateAIs(OK, validateAIrequisites, "(01)12345678901231(3925)12599(3100)654321");
	test_validateAIs(OK, validateAIrequisites, "(01)12345678901231(3925)12599(3105)654321");
	test_validateAIs(OK, validateAIrequisites, "(01)12345678901231(3925)12599(3160)654321");
	test_validateAIs(OK, validateAIrequisites, "(01)12345678901231(3925)12599(3165)654321");
	test_validateAIs(OK, validateAIrequisites, "(01)12345678901231(3925)12599(3295)654321");
	test_validateAIs(OK, validateAIrequisites, "(01)12345678901231(3925)12599(3500)654321");
	test_validateAIs(OK, validateAIrequisites, "(01)12345678901231(3925)12599(3575)654321");
	test_validateAIs(OK, validateAIrequisites, "(01)12345678901231(3925)12599(3600)654321");
	test_validateAIs(OK, validateAIrequisites, "(01)12345678901231(3925)12599(3695)654321");

	// (8030) req=00,01+21,253,255,8003,8004,8006+21,8010+8011,8017,8018
	test_validateAIs(REQUIRED_AIS_NOT_SATISFIED, validateAIrequisites, "(8030)DIGSIGNATURE");
	test_validateAIs(OK, validateAIrequisites, "(8030)DIGSIGNATURE(00)123456789012345675");
	test_validateAIs(REQUIRED_AIS_NOT_SATISFIED, validateAIrequisites, "(8030)DIGSIGNATURE(01)12345678901231");
	test_validateAIs(OK, validateAIrequisites, "(8030)DIGSIGNATURE(01)12345678901231(21)ABC123");
	test_validateAIs(OK, validateAIrequisites, "(8030)DIGSIGNATURE(253)1234567890128X");
	test_validateAIs(OK, validateAIrequisites, "(8030)DIGSIGNATURE(255)12345678901280");
	test_validateAIs(OK, validateAIrequisites, "(8030)DIGSIGNATURE(8003)01234567890128X");
	test_validateAIs(OK, validateAIrequisites, "(8030)DIGSIGNATURE(8004)01234567890");
	test_validateAIs(REQUIRED_AIS_NOT_SATISFIED, validateAIrequisites, "(8030)DIGSIGNATURE(8006)123456789012310102");
	test_validateAIs(OK, validateAIrequisites, "(8030)DIGSIGNATURE(8006)123456789012310102(21)ABC123");
	test_validateAIs(REQUIRED_AIS_NOT_SATISFIED, validateAIrequisites, "(8030)DIGSIGNATURE(8010)1234567890");
	test_validateAIs(OK, validateAIrequisites, "(8030)DIGSIGNATURE(8010)1234567890(8011)123456789012");
	test_validateAIs(OK, validateAIrequisites, "(8030)DIGSIGNATURE(8017)123456789012345675");
	test_validateAIs(OK, validateAIrequisites, "(8030)DIGSIGNATURE(8018)123456789012345675");


	/*
	 * AI (8030) digital signatures require serialised components with AIs (253), (255) and (8003)
	 *
	 */

	test_validateAIs(OK, validateDigSigRequiresSerialisedKey, "(253)1234567890128");
	test_validateAIs(SERIAL_NOT_PRESENT, validateDigSigRequiresSerialisedKey, "(253)1234567890128(8030)ABCD1234");
	test_validateAIs(OK, validateDigSigRequiresSerialisedKey, "(253)1234567890128X(8030)ABCD1234");

	test_validateAIs(OK, validateDigSigRequiresSerialisedKey, "(255)1234567890128");
	test_validateAIs(SERIAL_NOT_PRESENT, validateDigSigRequiresSerialisedKey, "(255)1234567890128(8030)ABCD1234");
	test_validateAIs(OK, validateDigSigRequiresSerialisedKey, "(255)12345678901280(8030)ABCD1234");

	test_validateAIs(OK, validateDigSigRequiresSerialisedKey, "(8003)01234567890128");
	test_validateAIs(SERIAL_NOT_PRESENT, validateDigSigRequiresSerialisedKey, "(8003)01234567890128(8030)ABCD1234");
	test_validateAIs(OK, validateDigSigRequiresSerialisedKey, "(8003)01234567890128X(8030)ABCD1234");

#undef test_validateAIs

	gs1_encoder_free(ctx);

}


#endif  /* UNIT_TESTS */

