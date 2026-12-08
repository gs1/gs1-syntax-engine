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
#include <limits.h>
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
#include "dl.h"
#include "tr.h"


#define CANONICAL_DL_STEM "https://id.gs1.org"
#ifndef DL_KEY_QUALIFIER_INITIAL_CAPACITY
#define DL_KEY_QUALIFIER_INITIAL_CAPACITY 50
#endif

// Bounds the 2^n key-qualifier combinations; real dictionary uses at most 3
#define MAX_DL_KEY_QUALIFIERS 5

// The key-qualifier expansion emits 2^n entries, counted in an int
GS1_ENCODERS_STATIC_ASSERT((1ULL << MAX_DL_KEY_QUALIFIERS) <= INT_MAX);

// Each AI's DL path position is held in uint8_t, with UINT8_MAX reserved as
// the data-attribute sentinel, which must be outside the range of possible
// path positions
GS1_ENCODERS_STATIC_ASSERT(MAX_AIS < DL_PATH_ORDER_ATTRIBUTE);


/*
 *  Set of characters that are permissible in URIs, including percent
 *
 */
static const char *uriCharacters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._~:/?#[]@!$&'()*+,;=%";


/*
 *  Set of unreserved characters that do not require escaping when used in URI
 *  components (path elements and query parameter values):
 *
 *      ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._~
 *
 */
static inline __ATTR_CONST bool isURIunreservedCharacters(unsigned char c) {
	return ( (c>='A' && c<='Z') || (c>='a' && c<='z') ||
		 (c>='0' && c<='9') ||
		 c=='-' || c=='.' || c=='_' || c=='~' );
}


/*
 *  Set of characters in urlCharacters that are illegal in a domain
 *
 *     _~?#@!$&'()*+,;=%
 *
 */
static inline __ATTR_CONST bool isBadDomainChar(char c) {
	return c == '_' || c == '~' || c == '?' || c == '#'  || c == '@' ||
	       c == '!' || c == '$' || c == '&' || c == '\'' || c == '(' ||
	       c == ')' || c == '*' || c == '+' || c == ','  || c == ';' ||
	       c == '=' || c == '%';
}


/*
 *  Convenience alphas (deprecated)
 *
 */
struct alpha_ai_s {
	char alpha[6];
	char ai[MAX_AI_LEN+1];
};

static const struct alpha_ai_s alpha_ai_map[] = {
	{ "cpid",  "8010" },
	{ "cpsn",  "8011" },
	{ "cpv",   "22"   },
	{ "gcn",   "255"  },
	{ "gdti",  "253"  },
	{ "giai",  "8004" },
	{ "ginc",  "401"  },
	{ "gln",   "414"  },
	{ "glnx",  "254"  },
	{ "gmn",   "8013" },
	{ "grai",  "8003" },
	{ "gsin",  "402"  },
	{ "gsrn",  "8018" },
	{ "gsrnp", "8017" },
	{ "gtin",  "01"   },
	{ "itip",  "8006" },
	{ "lot",   "10"   },
	{ "party", "417"  },
	{ "refno", "8020" },
	{ "ser",   "21"   },
	{ "srin",  "8019" },
	{ "sscc",  "00"   },
};


/*
 *  Return the AI entry corresponding to a convenience alpha
 *
 */
struct alpha_len_s {
	const char* alpha;
	size_t len;
};

static __ATTR_PURE int compareAlphaAI(const void* const needle, const void* const haystack, const size_t index) {

	const struct alpha_len_s* const alpha_len = (const struct alpha_len_s*)needle;
	const struct alpha_ai_s* map = (const struct alpha_ai_s*)haystack;
	const size_t map_len = strlen(map[index].alpha);
	const size_t min_len = (alpha_len->len < map_len) ? alpha_len->len : map_len;
	int cmp;

	cmp = memcmp(map[index].alpha, alpha_len->alpha, min_len);
	if (cmp != 0)
		return cmp;

	if (map_len != alpha_len->len)
		return (map_len > alpha_len->len) ? 1 : -1;

	return 0;

}

static const struct aiEntry* aiEntryFromAlpha(const gs1_encoder* const ctx, const char* const alpha, const size_t len, const char** const ai) {

	const struct aiEntry *entry;
	struct alpha_len_s alpha_len = { .alpha = alpha, .len = len };
	const ptrdiff_t index = gs1_binarySearch(&alpha_len, alpha_ai_map, SIZEOF_ARRAY(alpha_ai_map), compareAlphaAI, NULL);

	if (index < 0)
		return NULL;

	*ai = alpha_ai_map[index].ai;
	entry = gs1_lookupAIentry(ctx, *ai, strlen(*ai));

	return entry;		// NULL if a loaded Syntax Dictionary lacks the AI

}


#ifndef EXCLUDE_SYNTAX_DICTIONARY_LOADER

/*
 *  Load the list of valid DL key-qualifier associations from the attrs of the
 *  AI table entries. The embedded table's list is precomputed instead, by
 *  build-embedded-ai-table.pl.
 *
 *  We store the set of all valid key/key-qualifier associations as a sorted
 *  array of space-separated AI sequences which we can efficiently search.
 *
 */
static bool addDLkeyQualifiers(gs1_encoder* const ctx, char*** const dlKeyQualifiers, size_t* const pos, size_t* const cap, const char* const key, const size_t key_len, const char* const qualifiers, size_t qualifiers_len) {

	int i, j, num;
	size_t req;
	gs1_tok_t tok;
	char **addedQualifiers;

	/*
	 *  Count number of qualifiers passed in
	 *
	 */
	for (i = 0, num = 0; i < (int)qualifiers_len; i++)
		if (qualifiers[i] == ',')
			num++;
	if (qualifiers_len > 0)
		num++;

	if (num > MAX_DL_KEY_QUALIFIERS) {
		SET_ERR(TOO_MANY_DL_KEY_QUALIFIERS);
		return false;
	}

	/*
	 *  Grow dlKeyQualifiers if necessary
	 *
	 */
	req = (size_t)1 << num;
	if (*pos + req >= *cap) {

		char **reallocDLkeyQualifiers = GS1_ENCODERS_REALLOC(*dlKeyQualifiers, (*pos + req) * sizeof(char *));

		if (!reallocDLkeyQualifiers) {
			SET_ERR(FAILED_TO_REALLOC_FOR_KEY_QUALIFIERS);
			return false;
		}
		*dlKeyQualifiers = reallocDLkeyQualifiers;
		*cap = (*pos + req);

	}

	/*
	 *  Rebase at current position for remainder of function
	 *
	 */
	addedQualifiers = *dlKeyQualifiers + *pos;

	/*
	 *  Create entries for all valid choices of AIs from the full
	 *  key-qualifier sequence
	 *
	 */
	*addedQualifiers = GS1_ENCODERS_MALLOC(key_len + 1);
	if (!*addedQualifiers) {
		SET_ERR(FAILED_TO_MALLOC_FOR_KEY_QUALIFIERS);
		return false;
	}
	memcpy(*addedQualifiers, key, key_len);
	(*addedQualifiers)[key_len] = '\0';
	(*pos)++;

	tok = (gs1_tok_t) { .len = qualifiers_len };
	for (i = 0, j = 1, gs1_tokenise(qualifiers, ',', &tok);
	     i < num;
	     i++, j *= 2, gs1_tokenise(NULL, ',', &tok)) {

		int k;

		for (k = 0; k < j; k++) {

			size_t q_len = strlen(addedQualifiers[k]);
			size_t total_len = q_len + 1 + tok.len + 1;	// "<Q> <token>\0"
			char *q_new;

			assert(total_len <= MAX_AI_ATTR_LEN + 1);		// Must fit in original buf size

			q_new = GS1_ENCODERS_MALLOC(total_len);
			if (!q_new) {
				SET_ERR(FAILED_TO_MALLOC_FOR_KEY_QUALIFIERS);
				return false;
			}

			memcpy(q_new, addedQualifiers[k], q_len);
			q_new[q_len] = ' ';
			memcpy(q_new + q_len + 1, tok.ptr, tok.len);
			q_new[q_len + 1 + tok.len] = '\0';

			addedQualifiers[k + j] = q_new;
			(*pos)++;

		}

	}

	return true;

}

// Add the key-qualifier sequences given by the "dlpkey" attributes of an AI
static bool addDLkeyQualifiersFromAttrs(gs1_encoder* const ctx, char*** const dlKeyQualifiers, size_t* const pos, size_t* const cap, const char* const key, const size_t key_len, const char* const attrs) {

	gs1_tok_t tok;
	bool more;

	tok = (gs1_tok_t) { .len = 0 };
	for (more = gs1_tokenise(attrs, ' ', &tok); more; more = gs1_tokenise(NULL, ' ', &tok)) {

		gs1_tok_t tok2;
		bool more2;

		if (tok.len == 6 && strncmp(tok.ptr, "dlpkey", 6) == 0) {
			if (!addDLkeyQualifiers(ctx, dlKeyQualifiers, pos, cap, key, key_len, "", 0))
				return false;
			continue;
		}

		if (tok.len <= 7 || strncmp(tok.ptr, "dlpkey=", 7) != 0)
			continue;

		tok2 = (gs1_tok_t) { .len = tok.len - 7 };
		for (more2 = gs1_tokenise(tok.ptr + 7, '|', &tok2); more2; more2 = gs1_tokenise(NULL, '|', &tok2))
			if (!addDLkeyQualifiers(ctx, dlKeyQualifiers, pos, cap, key, key_len, tok2.ptr, tok2.len))
				return false;

	}

	return true;

}

static __ATTR_PURE int q_cmp(const void* const a, const void* const b) {
	return strcmp(*(const char**)a, *(const char**)b);
}

bool gs1_populateDLkeyQualifiers(gs1_encoder* const ctx) {

	int i = 0;
	size_t pos = 0, cap = DL_KEY_QUALIFIER_INITIAL_CAPACITY;

	char **dlKeyQualifiers = GS1_ENCODERS_MALLOC(cap * sizeof(char *));
	if (!dlKeyQualifiers) {
		SET_ERR(FAILED_TO_MALLOC_FOR_KEY_QUALIFIERS);
		return false;
	}

	/*
	 *  Parse the "dlpkey" attributes of each AI of each entry's range
	 *
	 */
	for (i = 0; i < (int)ctx->aiTableEntries; i++) {

		const struct aiEntry* const entry = &ctx->aiTable[i];
		const size_t last = (size_t)entry->ailen - 1;
		char key[MAX_AI_LEN];

		memcpy(key, entry->aiFirst, entry->ailen);
		for (; key[last] <= entry->aiLastDigit; key[last]++)
			if (!addDLkeyQualifiersFromAttrs(ctx, &dlKeyQualifiers, &pos, &cap, key, entry->ailen, entry->attrs))
				goto fail;

	}

	/*
	 *  Sort the entries so that we can lookup using a binary search
	 *
	 */
	gs1_insertionSort(dlKeyQualifiers, pos, sizeof(dlKeyQualifiers[0]), q_cmp);

	ctx->dlKeyQualifiersOwned = dlKeyQualifiers;
	ctx->dlKeyQualifiers = (const char *const *)dlKeyQualifiers;	// C has no implicit conversion that adds const at both levels
	ctx->numDLkeyQualifiers = (int)pos;

	return true;

fail:

	/*
	 * Release what we have allocated so far
	 *
	 */
	while (pos > 0)
		GS1_ENCODERS_FREE(dlKeyQualifiers[--pos]);
	GS1_ENCODERS_FREE(dlKeyQualifiers);

	return false;

}


#endif  /* EXCLUDE_SYNTAX_DICTIONARY_LOADER */


void gs1_freeDLkeyQualifiers(gs1_encoder* const ctx) {

	assert(ctx);

	if (ctx->dlKeyQualifiersOwned) {
		int i;
		for (i = 0; i < ctx->numDLkeyQualifiers; i++)
			GS1_ENCODERS_FREE(ctx->dlKeyQualifiersOwned[i]);
		GS1_ENCODERS_FREE(ctx->dlKeyQualifiersOwned);
		ctx->dlKeyQualifiersOwned = NULL;
	}

	ctx->dlKeyQualifiers = NULL;
	ctx->numDLkeyQualifiers = 0;

}


/*
 *  Find an entry in the keyQualifier list matching the given AIs, returning
 *  the position in the list or -1 if missing
 *
 */
static __ATTR_PURE int compareDLKeyQualifier(const void* const key, const void* const array, const size_t index) {
	const char* const aiseq = (const char*)key;
	const char* const * const qualifiers = (const char* const *)array;
	return strcmp(qualifiers[index], aiseq);
}

static int getDLpathAIseqEntry(const gs1_encoder* const ctx, const char (*ais)[MAX_AI_LEN+1], const int len) {

	char aiseq[MAX_AIS * (MAX_AI_LEN + 1)];
	char *p;
	int i;
	ptrdiff_t index;

	assert(len >= 1);
	assert((size_t)len * (MAX_AI_LEN + 1) <= sizeof(aiseq));

	p = aiseq;

	/*
	 *  Build a space separated AI sequence string
	 *
	 */
	for (i = 0; i < len; i++) {
		const char *q = ais[i];
		if (i > 0) *p++ = ' ';
		while (*q) *p++ = *q++;
	}
	*p = '\0';

	/*
	 *  Search for it in the list of valid key-qualifier associations.
	 *
	 */
	index = gs1_binarySearch(aiseq, ctx->dlKeyQualifiers, (size_t)ctx->numDLkeyQualifiers,
				 compareDLKeyQualifier, NULL);

	return (index >= 0) ? (int)index : -1;

}

static inline bool isValidDLpathAIseq(const gs1_encoder* const ctx, const char (*ais)[MAX_AI_LEN+1], const int len) {
	return getDLpathAIseqEntry(ctx, ais, len) != -1;
}

// Copy an AI, which needn't be followed by a NUL, into an element of an AI sequence
static inline void copyAI(char* const dst, const char* const ai, const size_t ailen) {
	assert(ailen <= MAX_AI_LEN);
	memcpy(dst, ai, ailen);
	dst[ailen] = '\0';
}

static inline bool isDLpkey(const gs1_encoder* const ctx, const char* const ai, const size_t ailen) {
	char seq[1][MAX_AI_LEN+1];
	copyAI(seq[0], ai, ailen);
	return getDLpathAIseqEntry(ctx, (const char (*)[MAX_AI_LEN+1])seq, 1) != -1;
}


static inline __ATTR_CONST uint8_t hex_nibble(char c) {
	if (c >= '0' && c <= '9') return (uint8_t)(c - '0');
	if (c >= 'A' && c <= 'F') return (uint8_t)(c - 'A' + 10);
	if (c >= 'a' && c <= 'f') return (uint8_t)(c - 'a' + 10);
	return UINT8_MAX;
}

static ptrdiff_t URIunescape(char* const out, size_t maxlen, const char* const in, const size_t inlen, const bool is_query_component) {

	size_t i, j;

	assert(in);
	assert(out);

	for (i = 0, j = 0; i < inlen && j < maxlen; i++, j++) {
		if (i + 2 < inlen && in[i] == '%') {
			uint8_t hi = hex_nibble(in[i+1]);
			uint8_t lo = hex_nibble(in[i+2]);
			if (hi == UINT8_MAX || lo == UINT8_MAX) {	// Invalid hex character
				out[j] = '%';
				continue;
			}
			out[j] = (char)((hi << 4) | lo);
			if (out[j] == 0)				// Illegal null
				return 0;
			i += 2;
		} else if (is_query_component && in[i] == '+')
			out[j] = ' ';
		else
			out[j] = in[i];
	}
	out[j] = '\0';

	return (i == inlen) ? (ptrdiff_t)j : -1;

}


static ptrdiff_t URIescape(char* const out, const size_t maxlen, const char* const in, const size_t inlen, const bool is_query_component) {

	static const char HEX[] = "0123456789ABCDEF";
	size_t i, j;

	assert(in);
	assert(out);

	for (i = 0, j = 0; i < inlen && j < maxlen; i++) {
		const unsigned char c = (unsigned char)in[i];

		if (isURIunreservedCharacters(c))
			out[j++] = (char)c;
		else if (c == ' ' && is_query_component)
			out[j++] = '+';
//		else if (c == '+' && !is_query_component)		// Encoding '+' as '%2d' in path info is preferred
//			out[j++] = '+';
		else if (j+2 < maxlen) {
			out[j++] = '%';
			out[j++] = HEX[c >> 4];
			out[j++] = HEX[c & 0x0F];
		} else
			break;		/* Out of space */
	}
	out[j] = '\0';

	return (i == inlen) ? (ptrdiff_t)j : -1;

}


/*
 * Look up an AI entry, resolving a convenience alpha when the feature is
 * enabled. Also yields the AI itself, which is that denoted by an alpha.
 *
 */
static const struct aiEntry* lookupDLaiEntry(const gs1_encoder* const ctx, const char* const ai, const size_t ailen, const char** const resolvedAI, size_t* const resolvedAIlen) {

	const struct aiEntry *entry = NULL;

	if (ctx->permitConvenienceAlphas &&
	    ailen >= 3 && ailen <= 5 &&
	    (*ai < '0' || *ai > '9'))			// Possible convenience alpha
		entry = aiEntryFromAlpha(ctx, ai, ailen, resolvedAI);

	if (entry) {
		*resolvedAIlen = entry->ailen;
		return entry;
	}

	*resolvedAI = ai;
	*resolvedAIlen = ailen;
	return gs1_lookupAIentry(ctx, ai, ailen);

}


/*
 * Emit an AI and its percent-decoded value to the AI data string and record
 * the extracted AI value pair, with the checks and legacy transforms common to
 * path info and query parameter processing. The undecoded value directly
 * follows the AI and its terminating "/" or "=".
 *
 * Returns false on failure, with an error set.
 *
 */
static bool parseDLAIvaluePair(gs1_encoder* const ctx, const struct aiEntry* const entry,
		const char* const ai, const size_t ailen,	// AI as written in the URI
		const size_t rawvallen,				// Undecoded AI value length
		const char* const resolvedAI, const size_t resolvedAIlen,	// AI to emit, resolved from any convenience alpha
		const uint8_t dlPathOrder,
		bool* const fnc1req, char* const dataStr, size_t* const dataStr_len) {

	const bool isQueryParam = dlPathOrder == DL_PATH_ORDER_ATTRIBUTE;
	const char* const val = ai + ailen + 1;
	const char *outai, *outval;
	ptrdiff_t vallen;
	const size_t dataStrCap = MAX_DATA;	// dataStr is written from the start

	DEBUG_PRINT("    Extracted AI: (%.*s)\n", (int)ailen, ai);

	// Write out the AI
	if (*fnc1req)
		writeDataStr("^", 1, dataStr_len);			// Write FNC1, if required
	outai = dataStr + *dataStr_len;					// Save start of AI for AI data
	writeDataStr(resolvedAI, resolvedAIlen, dataStr_len);		// Might be an "unknown AI"
	*fnc1req = entry->fnc1;						// Record if required before next AI

	// Now process the AI value
	if (rawvallen == 0) {
		SET_ERR_V_COND(isQueryParam,
			       AI_VALUE_QUERY_ELEMENT_IN_EMPTY,
			       AI_VALUE_PATH_ELEMENT_IS_EMPTY,
			       (int)ailen, ai);
		goto fail;
	}

	// Save start of value for AI value
	outval = dataStr + *dataStr_len;

	// Reverse percent encoding
	vallen = URIunescape(dataStr + *dataStr_len, MAX_DATA - *dataStr_len, val, rawvallen, isQueryParam);
	assert(vallen >= 0);	// URI decoding should not overflow
	if (vallen == 0) {
		SET_ERR_V_COND(isQueryParam,
			       DECODED_AI_VALUE_FROM_QUERY_PARAMS_CONTAINS_ILLEGAL_NULL,
			       DECODED_AI_FROM_DL_PATH_INFO_CONTAINS_ILLEGAL_NULL,
			       (int)ailen, ai);
		goto fail;
	}

	// Legacy handling of AI (01) to pad up to a GTIN-14, when feature enabled
	if (ctx->permitZeroSuppressedGTINinDLuris && resolvedAIlen == 2 && memcmp(resolvedAI, "01", 2) == 0 &&
	    (vallen == 13 || vallen == 12 || vallen == 8)) {
		char *v = dataStr + *dataStr_len;
		// LCOV_EXCL_START: unreachable for MAX_DATA >= 33: no URI that long extracts to more than its length, even expanding two GTINs before duplicates are rejected; defence in depth for the unguarded 14-byte write below
		if (*dataStr_len + 14 > MAX_DATA) {
			SET_ERR_V(DATA_TOO_LONG, MAX_DATA);
			goto fail;
		}
		// LCOV_EXCL_STOP
		memmove(v + 14 - vallen, v, (size_t)vallen);	// Right-align, then zero-fill
		memset(v, '0', (size_t)(14 - vallen));
		v[14] = '\0';
		vallen = 14;
	}

	// Update dataStr length and NULL terminate
	*dataStr_len += (size_t)vallen;
	dataStr[*dataStr_len] = '\0';

	DEBUG_PRINT("    Extracted value: %.*s\n", (int)vallen, outval);

	// Perform certain checks at parse time, before processing the
	// components with the linters
	if (!gs1_aiValLengthContentCheck(ctx, ai, ailen, entry, outval, (size_t)vallen))
		goto fail;

	// Update the AI data
	if (!gs1_appendAIvalue(ctx, aiValue_aival, entry, outai, (uint8_t)resolvedAIlen, outval, (uint16_t)vallen, dlPathOrder))
		goto fail;

	return true;

fail:

	return false;

}


/*
 * Parse a GS1 DL URI, validating the key to key-qualifier associations in the
 * path information, and convert it to a regular AI data string with ^ = FNC1,
 * extracting AI data for HRI purposes.
 *
 */
bool gs1_parseDLuri(gs1_encoder* const ctx, char* const dlData, char* const dataStr) {

	char* p, *r;
	char* pi = NULL;	// Path info
	char* qp = NULL;	// Query params
	char* fr = NULL;	// Fragment
	char* dp = NULL;	// DL path info
	bool ret;
	bool fnc1req = true;
	char pathAIseq[MAX_AIS][MAX_AI_LEN+1] = {{0}};
	int numPathAIs;
	int i;
	size_t dataStr_len = 0;

	assert(ctx);
	assert(dlData);
	assert(strlen(dlData) <= MAX_DATA);	// So the extracted element string fits dataStr

	*dataStr = '\0';
	ctx->err = gs1_encoder_eNO_ERROR;
	*ctx->errMsg = '\0';
	ctx->linterErr = GS1_LINTER_OK;
	*ctx->linterErrMarkup = '\0';

	DEBUG_PRINT("\nParsing DL data: %s\n", dlData);

	p = dlData;

	if (p[strspn(p, uriCharacters)] != '\0') {
		SET_ERR(URI_CONTAINS_ILLEGAL_CHARACTERS);
		goto fail;
	}

	if (strncmp(p, "https://", 8) == 0 || strncmp(p, "HTTPS://", 8) == 0)
		p += 8;
	else if (strncmp(p, "http://", 7) == 0 || strncmp(p, "HTTP://", 7) == 0)
		p += 7;
	else {
		SET_ERR(URI_CONTAINS_ILLEGAL_SCHEME);
		goto fail;
	}

	DEBUG_PRINT("  Scheme %.*s\n", (int)(p-dlData-3), dlData);

	// Scan domain for '/' delimiter while validating characters
	r = p;
	while (*r && *r != '/') {
		if (isBadDomainChar(*r)) {
			SET_ERR(DOMAIN_CONTAINS_ILLEGAL_CHARACTERS);
			goto fail;
		}
		r++;
	}
	if (*r != '/' || r-p < 1) {
		SET_ERR(URI_MISSING_DOMAIN_AND_PATH_INFO);
		goto fail;
	}

	DEBUG_PRINT("  Domain: %.*s\n", (int)(r-p), p);

	pi = p = r;					// Skip the domain name

	// Fragment character delimits end of data
	if ((fr = strchr(pi, '#')) != NULL)
		*fr++ = '\0';

	// Query parameter marker delimits end of path info
	if ((qp = strchr(pi, '?')) != NULL)
		*qp++ = '\0';

	DEBUG_PRINT("  Path info: %s\n", pi);

	// Search backwards from the end of the path info looking for an
	// "/AI/value" pair where AI is a DL primary key
	r = pi + strlen(pi);				// Start from end
	while (r > pi) {
		const struct aiEntry* entry;
		const char *resolvedAI;
		size_t ailen, resolvedAIlen;

		// Find previous slash by scanning backwards
		while (r > pi && *--r != '/') ;
		if (r == pi) break;			// No more slashes

		*p = '/';				// Restore original pair separator
							// Clobbers first character of path
							// info on first iteration

		// Find start of AI
		p = r - 1;
		while (p >= pi && *p != '/') p--;
		assert(p >= pi);  // pi points at the leading '/' of the path, so the backward scan to '/' always stops at pi

		DEBUG_PRINT("      %s\n", p);

		ailen = (size_t)(r-p-1);

		entry = lookupDLaiEntry(ctx, p+1, ailen, &resolvedAI, &resolvedAIlen);
		if (!entry)
			break;

		if (isDLpkey(ctx, resolvedAI, resolvedAIlen)) {		// Found root of DL path info
			dp = p;
			break;
		}

		// Continue backwards from current position (p points to start of AI)
		r = p;

	}

	if (!dp) {
		SET_ERR(NO_GS1_DL_KEYS_FOUND_IN_PATH_INFO);
		goto fail;
	}

	DEBUG_PRINT("  Stem: %.*s\n", (int)(dp-dlData), dlData);

	DEBUG_PRINT("  DL path info: %s\n", dp);

	// Process each AI value pair in the DL path info
	p = dp;
	numPathAIs = 0;
	while (*p) {

		const struct aiEntry* entry;
		size_t ailen, resolvedAIlen;
		const char *ai, *resolvedAI;

		assert(*p == '/');
		r = strchr(++p, '/');
		assert(r);

		// Process the AI which is known to be valid since we previously walked over it
		ai = p;
		ailen = (size_t)(r-p);
		entry = lookupDLaiEntry(ctx, ai, ailen, &resolvedAI, &resolvedAIlen);
		assert(entry);

		// Now process the AI value
		++r;
		p = r;
		while (*p && *p != '/') p++;	// Find next '/' or end of string

		if (!parseDLAIvaluePair(ctx, entry, ai, ailen, (size_t)(p-r),
					resolvedAI, resolvedAIlen, (uint8_t)numPathAIs,
					&fnc1req, dataStr, &dataStr_len))
			goto fail;

		numPathAIs++;

	}

	numPathAIs = ctx->numAIs;

	if (qp)
		DEBUG_PRINT("  Query params: %s\n", qp);

	if (!qp)					// Skip the loop rather than test p within it
		goto no_query_params;

	p = qp;
	while (*p) {

		const struct aiEntry* entry = NULL;
		size_t ailen = 0;
		const char *ai, *e;

		// Process the AI
		while (*p == '&')				// Jump any & separators
			p++;
		r = p;
		while (*r && *r != '&') r++;			// Find next '&' or end of string

		// Discard parameters with no value
		if ((e = memchr(p, '=', (size_t)(r-p))) == NULL) {
			DEBUG_PRINT("    Skipped singleton:   %.*s\n", (int)(r-p), p);
			goto add_ignored_query_param_to_ai_data;	// Undecoded, "non-AI" data value!
		}

		// Numeric-only query parameters not matching an AI aren't allowed
		ai = p;
		ailen = (size_t)(e-p);
		if (gs1_allDigits((uint8_t*)p, ailen) && (entry = gs1_lookupAIentry(ctx, p, ailen)) == NULL) {
			SET_ERR_V(UNKNOWN_AI_IN_QUERY_PARAMS, (int)ailen, p);
			goto fail;
		}

		// Skip non-numeric query parameters
		if (!entry) {
			DEBUG_PRINT("    Skipped:   %.*s\n", (int)(r-p), p);
			goto add_ignored_query_param_to_ai_data;	// Undecoded, "non-AI" data value!
		}

		if (!parseDLAIvaluePair(ctx, entry, ai, ailen, (size_t)(r-e-1),
					ai, ailen, DL_PATH_ORDER_ATTRIBUTE,
					&fnc1req, dataStr, &dataStr_len))
			goto fail;

		p = r;
		continue;

add_ignored_query_param_to_ai_data:

		if (!gs1_appendAIvalue(ctx, alValue_dlign, NULL, NULL, (uint8_t)ailen, p, (uint16_t)(r-p), DL_PATH_ORDER_ATTRIBUTE))
			goto fail;

		p = r;

	}

no_query_params:

	if (fr)
		DEBUG_PRINT("  Fragment: %s\n", fr);

	DEBUG_PRINT("Parsing DL data successful: %s\n", dataStr);

	ret = true;

	/*
	 *  Validate that the AI sequence in the path info is a valid
	 *  key-qualifier association
	 *
	 */
	assert(numPathAIs <= (int)SIZEOF_ARRAY(pathAIseq));
	for (i = 0; i < numPathAIs; i++) {

		const struct aiValue* ai = &ctx->aiData[i];

		assert(ai->dlPathOrder != DL_PATH_ORDER_ATTRIBUTE && ai->dlPathOrder < numPathAIs);

		copyAI(pathAIseq[ai->dlPathOrder], ai->ai, ai->ailen);

	}
	if (!isValidDLpathAIseq(ctx, (const char (*)[MAX_AI_LEN+1])pathAIseq, numPathAIs)) {
		SET_ERR(INVALID_KEY_QUALIFIER_SEQUENCE);
		ret = false;
		goto out;
	}

	// Validate that attributes in the query params are valid and do not
	// instead belong within path info
	if (numPathAIs < MAX_AIS) {
		int k;
		char seq[MAX_AIS + 1][MAX_AI_LEN+1] = {{0}};

		assert(numPathAIs + 1 <= (int)SIZEOF_ARRAY(seq));

		// Sort AIs to enable O(n) duplicate check
		gs1_sortAIs(ctx);

		// First, check for duplicate AIs in attributes using sorted array - O(n) instead of O(n²)
		// Forbid duplicate AIs
		for (k = 0; k < ctx->numSortedAIs - 1; k++) {
			const struct aiValue* const ai = ctx->sortedAIs[k];
			const struct aiValue* const ai2 = ctx->sortedAIs[k+1];

			if (ai->ailen == ai2->ailen &&
			    memcmp(ai->ai, ai2->ai, ai->ailen) == 0) {
				SET_ERR_V(DUPLICATE_AI, ai->ailen, ai->ai);
				ret = false;
				goto out;
			}
		}

		// Now validate each attribute AI
		for (k = 0; k < ctx->numSortedAIs; k++) {

			const struct aiValue* const ai = ctx->sortedAIs[k];
			int j;

			if (ai->dlPathOrder != DL_PATH_ORDER_ATTRIBUTE)
				continue;

			assert(ai->aiEntry);

			// Check that the AI is a permitted DL URI data attribute
			if (ai->aiEntry->dlDataAttr == NO_DATA_ATTR ||
			    (ai->aiEntry->dlDataAttr == XX_DATA_ATTR && ctx->validationTable[gs1_encoder_vUNKNOWN_AI_NOT_DL_ATTR].enabled)) {
				SET_ERR_V(AI_IS_NOT_VALID_DATA_ATTRIBUTE, ai->ailen, ai->ai);
				ret = false;
				goto out;
			}

			// Trial the AI at each non-initial position of the
			// path info to see if it results in a valid
			// key-qualifier sequence
			for (j = 1; j <= numPathAIs; j++) {

				memcpy(&seq[0], &pathAIseq[0], (size_t)j * sizeof(seq[0]));
				copyAI(seq[j], ai->ai, ai->ailen);
				memcpy(&seq[j+1], &pathAIseq[j], (size_t)(numPathAIs-j) * sizeof(seq[0]));

				if (getDLpathAIseqEntry(ctx, (const char (*)[MAX_AI_LEN+1])seq, numPathAIs + 1) != -1) {
					SET_ERR_V(AI_SHOULD_BE_IN_PATH_INFO, seq[j]);
					ret = false;
					goto out;
				}

			}

		}
	}

	// Validate the data that we have written
	if (!gs1_processAIdata(ctx, dataStr, false))
		ret = false;

out:

	if (qp) {					// Restore original query parameter delimiter
//		*(qp-1) = '?';
		dlData[qp - dlData - 1] = '?';		// Ugly hack generates same code as above to satiate GCC 11
	}

	if (fr) {					// Restore original fragment delimiter
//		*(fr-1) = '#';
		dlData[fr - dlData - 1] = '#';  // Ditto
	}

	return ret;

fail:

	if (*ctx->errMsg == '\0')
		SET_ERR(DL_URI_PARSE_FAILED);  // LCOV_EXCL_LINE: belt-and-braces; every path reaching fail: already sets a specific error

	DEBUG_PRINT("Parsing DL data failed: %s\n", ctx->errMsg);

	*dataStr = '\0';
	ret = false;
	goto out;

}


/*
 * Emit a URI-escaped AI value pair to the output, as "/AI/value" path info or
 * an "AI=value&" query parameter.
 *
 * Returns false when the output does not fit the remaining available space.
 *
 */
static bool emitDLAIvaluePair(char** const pp, size_t* const avail, const struct aiValue* const ai, const bool isQueryParam) {

	char *p = *pp;
	const size_t lead = isQueryParam ? 0 : 1;	// Leading "/" of a path element
	ptrdiff_t len;

	// Need room for the punctuated AI, the escaped value and a trailing NUL or '&'
	if (*avail < (size_t)ai->ailen + lead + 3)
		return false;

	len = URIescape(p + lead + ai->ailen + 1, *avail - (size_t)ai->ailen - lead - 2, ai->value, ai->vallen, isQueryParam);
	if (len < 0)					// Escaped value did not fit
		return false;

	if (!isQueryParam)
		*p++ = '/';
	memcpy(p, ai->ai, ai->ailen);
	p += ai->ailen;
	*p++ = isQueryParam ? '=' : '/';
	p += len;
	if (isQueryParam)
		*p++ = '&';

	*avail -= (size_t)ai->ailen + 2 + (size_t)len;
	*pp = p;

	return true;

}


// The emitted-AI bitfield in gs1_generateDLuri holds a bit for each AI element
GS1_ENCODERS_STATIC_ASSERT(CHAR_BIT * sizeof(uint64_t) >= MAX_AIS);


/*
 *  Generate a DL URI from the AI data
 *
 */
char* gs1_generateDLuri(gs1_encoder* const ctx, const char* const stem) {

	int i, maxQualifiers, numQualifiers = -1;
	const char *key = NULL;
	size_t key_len = 0;
	int keyEntry = -1, bestKeyEntry;
	char *p;
	size_t avail;					// Bytes free at p; tracked as we emit
	bool emitFixed;
	const char *stem_to_use;
	const struct aiValue* pathAIs[MAX_AIS] = { NULL };
	uint64_t emittedAIs = 0;			// Bit i is set once ctx->aiData[i] is emitted
	gs1_tok_t tok;
	bool more;

#define GS1_SET_AI_OUTPUT(ai) do {								\
	assert((ai) >= ctx->aiData && (ai) < ctx->aiData + ctx->numAIs);			\
	emittedAIs |= UINT64_C(1) << ((ai) - ctx->aiData);					\
} while (0)

#define GS1_GET_AI_OUTPUT(ai, exists) do {							\
	int j;											\
	for (exists = false, j = 0; !exists && j < ctx->numAIs; j++)				\
		exists = ((emittedAIs >> j) & 1) &&					\
			 ctx->aiData[j].ailen == (ai)->ailen &&					\
			 memcmp(ctx->aiData[j].ai, (ai)->ai, (ai)->ailen) == 0;			\
} while (0)

	assert(ctx);

	/*
	 *  Check whether we already have path orders for the elements, i.e.
	 *  the data originated from a GS1 DL URI, in which case we can just
	 *  output what we already have
	 *
	 */
	for (i = 0; i < ctx->numAIs; i++) {

		const struct aiValue* const ai = &ctx->aiData[i];

		if (ai->kind == aiValue_aival && ai->dlPathOrder != DL_PATH_ORDER_ATTRIBUTE) {
			assert(ai->dlPathOrder < MAX_AIS);
			pathAIs[ai->dlPathOrder] = ai;
			if (ai->dlPathOrder + 1 > numQualifiers)
				numQualifiers = ai->dlPathOrder + 1;
		}

	}

	if (numQualifiers != -1) {
		DEBUG_PRINT("  Skipping assignment of path order as already set");
		goto output;
	}

	/*
	 *  No path orders exists to be must assign them by hoisting as many
	 *  AIs as we can into the path
	 *
	 *  Select the first AI that is a valid primary key for a DL
	 *
	 */
	for (i = 0; i < ctx->numAIs; i++) {

		char seq[1][MAX_AI_LEN+1] = {{0}};
		int ke;
		const struct aiValue* const ai = &ctx->aiData[i];

		if (ai->kind != aiValue_aival)
			continue;

		assert(ai->aiEntry);

		copyAI(seq[0], ai->ai, ai->ailen);
		if ((ke = getDLpathAIseqEntry(ctx, (const char (*)[MAX_AI_LEN+1])seq, 1)) != -1) {
			keyEntry = ke;
			key = ctx->dlKeyQualifiers[keyEntry];
			key_len = strlen(key);
			break;
		}

	}

	if (keyEntry == -1) {
		SET_ERR(CANNOT_CREATE_DL_URI_WITHOUT_PRIMARY_KEY_AI);
		return NULL;
	}

	gs1_sortAIs(ctx);

	/*
	 *  Pick a maximum length key-qualifier sequence satisfied by the data
	 *
	 */
	DEBUG_PRINT("Considering DL key-qualifier sequences\n");
	bestKeyEntry = keyEntry;
	maxQualifiers = 0;
	while (++keyEntry < ctx->numDLkeyQualifiers) {

		bool satisfied = true;
		gs1_tok_t tok2;
		bool more2;

		tok2 = (gs1_tok_t) { .len = 0 };
		more2 = gs1_tokenise(ctx->dlKeyQualifiers[keyEntry], ' ', &tok2);
		assert(more2);
		(void)more2;				// Only read by assert()
		if (tok2.len != key_len || strncmp(tok2.ptr, key, key_len) != 0)
			break;

		numQualifiers = 0;
		while (gs1_tokenise(NULL, ' ', &tok2)) {

			assert(tok2.len >= MIN_AI_LEN && tok2.len <= MAX_AI_LEN);
			if (!gs1_existsInAIdata(ctx, tok2.ptr, tok2.len, NULL, NULL)) {
				satisfied = false;
				break;
			}
			numQualifiers++;
		}

		if (satisfied && numQualifiers > maxQualifiers) {
			maxQualifiers = numQualifiers;
			bestKeyEntry = keyEntry;
		}
		DEBUG_PRINT("  %s: %d qualifier matches\n", ctx->dlKeyQualifiers[keyEntry], numQualifiers);

	}
	DEBUG_PRINT("  Selected '%s'\n", ctx->dlKeyQualifiers[bestKeyEntry]);

	/*
	 *  Apply the path order from the sequence to the AI elements
	 *
	 */
	tok = (gs1_tok_t) { .len = 0 };
	for (more = gs1_tokenise(ctx->dlKeyQualifiers[bestKeyEntry], ' ', &tok), i = 0; more; more = gs1_tokenise(NULL, ' ', &tok), i++) {
		const struct aiValue *match = NULL;

		assert(tok.len >= MIN_AI_LEN && tok.len <= MAX_AI_LEN);		/* Validated at dictionary load */

		gs1_existsInAIdata(ctx, tok.ptr, tok.len, NULL, &match);
		assert(match);		// Should never fail since key-qualifier selection ensures all present

		pathAIs[i] = match;
	}
	numQualifiers = i;

output:

	/*
	 *  Now build the output
	 *
	 */
	p = ctx->outStr;
	avail = sizeof(ctx->outStr);
	stem_to_use = stem ? stem : CANONICAL_DL_STEM;

	// Emit the caller stem in a single pass, leaving room for a terminating NUL
	while (*stem_to_use && avail >= 2) {
		*p++ = *stem_to_use++;
		avail--;
	}
	if (*stem_to_use)			// Stem did not fit
		goto too_long;

	// Trim trailing slash (guarding against an empty stem)
	if (p != ctx->outStr && *(p-1) == '/') {
		p--;
		avail++;
	}

	/*
	 *  Output the path components in priority order (i.e. primary key AI,
	 *  then possible key-qualifier AIs)
	 *
	 */
	for (i = 0; i < numQualifiers; i++) {
		const struct aiValue* const ai = pathAIs[i];

		assert(ai);				// Should not have gaps in the path order

		if (!emitDLAIvaluePair(&p, &avail, ai, false))
			goto too_long;

		GS1_SET_AI_OUTPUT(ai);			// Mark as processed
	}

	// Each emitted path element leaves at least one free byte, so '?' fits
	*p++ = '?';
	avail--;

	/*
	 *  Output the query parameter components (i.e. attribute AIs) in received order (i.e. attribute AIs), fixed-length first
	 *
	 */
	emitFixed = true;
again:
	for (i = 0; i < ctx->numAIs; i++) {

		const struct aiValue* ai = &ctx->aiData[i];
		bool emitted;

		if (ai->kind != aiValue_aival ||
		    ai->dlPathOrder != DL_PATH_ORDER_ATTRIBUTE ||
		    ai->aiEntry->fnc1 == emitFixed)
			continue;

		// Check if we've already processed this AI
		GS1_GET_AI_OUTPUT(ai, emitted);
		if (emitted)
			continue;

		/*
		 *  Check that the AI is permitted as a data attribute
		 *
		 */
		if (ai->aiEntry->dlDataAttr == NO_DATA_ATTR ||
		    (ai->aiEntry->dlDataAttr == XX_DATA_ATTR && ctx->validationTable[gs1_encoder_vUNKNOWN_AI_NOT_DL_ATTR].enabled)) {
			SET_ERR_V(AI_IS_NOT_VALID_DATA_ATTRIBUTE, ai->ailen, ai->ai);
			*ctx->outStr = '\0';
			return NULL;
		}

		if (!emitDLAIvaluePair(&p, &avail, ai, true))
			goto too_long;

		GS1_SET_AI_OUTPUT(ai);		// Mark as processed

	}
	if (emitFixed) {
		emitFixed = false;
		goto again;
	}

	// Trim the final character, either '?' or '&'
	*(p-1) = '\0';

	return ctx->outStr;

too_long:

	SET_ERR(DL_URI_TOO_LONG);
	*ctx->outStr = '\0';
	return NULL;

#undef GS1_SET_AI_OUTPUT
#undef GS1_GET_AI_OUTPUT

}


#ifdef UNIT_TESTS

#define TEST_NO_MAIN
#include "acutest.h"
#include "unittest.h"


static void do_test_parseDLuri(gs1_encoder* const ctx, const char* const file, const int line, const gs1_encoder_err_t expect_err, const char* const dlData, const char* const expect) {

	const bool should_succeed = expect_err == gs1_encoder_eNO_ERROR;
	static char in[MAX_DATA+1];
	static char out[MAX_DATA+1];		// gs1_parseDLuri may write up to MAX_DATA
	char casename[256];

	snprintf(casename, sizeof(casename), "%s:%d: %s => %s", file, line, dlData, expect);
	TEST_CASE(casename);

	if (strlen(dlData) > MAX_DATA) return;	// Outside gs1_parseDLuri's contract; setDataStr rejects it

	ctx->numAIs = 0;
	ctx->numSortedAIs = 0;
	strcpy(in, dlData);
	TEST_CHECK(gs1_parseDLuri(ctx, in, out) ^ (!should_succeed));
	TEST_MSG("Err: %s", ctx->errMsg);
	TEST_CHECK(ctx->err == expect_err);
	TEST_MSG("Given: %s; Expected err: %d; Got err: %d (%s)", dlData, expect_err, ctx->err, ctx->errMsg);
	if (should_succeed) {
		gs1_sortAIs(ctx);
		TEST_CHECK(strcmp(out, expect) == 0);
		TEST_MSG("Given: %s; Got: %s; Expected: %s; Err: %s", dlData, out, expect, ctx->errMsg);
	}

	TEST_CHECK(strcmp(dlData, in) == 0);
	TEST_MSG("Input data was erroneously clobbered: %s", in);

}

/*
 *  Convert a DL URI to a regular AI string "^..."
 *
 */
void test_dl_parseDLuri(void) {

	gs1_encoder* ctx;
	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

#define test_parseDLuri(err, d, e) do {						\
	do_test_parseDLuri(ctx, __FILE__, __LINE__, gs1_encoder_e##err, d, e);	\
} while (0)

	test_parseDLuri(URI_CONTAINS_ILLEGAL_SCHEME, "", "");
	test_parseDLuri(URI_CONTAINS_ILLEGAL_SCHEME, "ftp://", "");
	test_parseDLuri(URI_MISSING_DOMAIN_AND_PATH_INFO, "http://", "");
	test_parseDLuri(URI_MISSING_DOMAIN_AND_PATH_INFO, "http:///", "");	// No domain
	test_parseDLuri(URI_MISSING_DOMAIN_AND_PATH_INFO, "http://a", "");	// No path info
	test_parseDLuri(NO_GS1_DL_KEYS_FOUND_IN_PATH_INFO, "http://a/", "");	// Pathological minimal domain but no AI info
	test_parseDLuri(NO_GS1_DL_KEYS_FOUND_IN_PATH_INFO, "http://a/b", "");	// No path info
	test_parseDLuri(NO_GS1_DL_KEYS_FOUND_IN_PATH_INFO, "http://a/b/", "");	// Pathological minimal domain but no AI info

	test_parseDLuri(OK,					// http
		"http://a/00/006141411234567890",
		"^00006141411234567890");

	test_parseDLuri(OK,					// HTTP
		"HTTP://a/00/006141411234567890",
		"^00006141411234567890");

	test_parseDLuri(OK,					// https
		"https://a/00/006141411234567890",
		"^00006141411234567890");

	test_parseDLuri(OK,					// HTTPS
		"HTTPS://a/00/006141411234567890",
		"^00006141411234567890");

	test_parseDLuri(URI_CONTAINS_ILLEGAL_SCHEME, "HtTp://a/b/00/006141411234567890", "");	// Mixed-case scheme forbidden

	test_parseDLuri(NO_GS1_DL_KEYS_FOUND_IN_PATH_INFO,	// No domain
		"https://00/006141411234567890",
		"");

	test_parseDLuri(OK,
		"https://a/01/12312312312333",
		"^0112312312312333");

	/*
	 *  To prevent ossification, we don't strictly validate the form of the
	 *  domain (IPv4/6, ports, etc.), only the characterset
	 *
	 */

	test_parseDLuri(OK,					// Puny code
		"https://xn--fsq.xn--0zwm56d/01/12312312312333",
		"^0112312312312333");

	test_parseDLuri(OK,					// Explicit FQDN
		"https://a./01/12312312312333",
		"^0112312312312333");

	test_parseDLuri(OK,					// Port specified
		"https://a:65535/01/12312312312333",
		"^0112312312312333");

	test_parseDLuri(OK,					// IPv4
		"https://192.0.2.1/01/12312312312333",
		"^0112312312312333");

	test_parseDLuri(OK,					// Valid IPv4 in decimal form!
		"https://3232235777/01/12312312312333",
		"^0112312312312333");

	test_parseDLuri(OK,					// Valid IPv4 in octal form!
		"https://0300.0250.01.01/01/12312312312333",
		"^0112312312312333");

	test_parseDLuri(OK,					// Valid IPv4 in octal form!
		"https://0xC0.0xA8.0x01.0x01/01/12312312312333",
		"^0112312312312333");

	test_parseDLuri(OK,
		"https://[2001:db8::1]/01/12312312312333",	// IPv6
		"^0112312312312333");

	test_parseDLuri(DOMAIN_CONTAINS_ILLEGAL_CHARACTERS,
		"https://[fe80::1%25lo]/01/12312312312333",	// IPv6 zone identifiers not useful
		"");

	test_parseDLuri(DOMAIN_CONTAINS_ILLEGAL_CHARACTERS,	// Bad character in domain
		"https://$a/006141411234567890",
		"");

	test_parseDLuri(DOMAIN_CONTAINS_ILLEGAL_CHARACTERS,	// Bad character in domain
		"https://a$/006141411234567890",
		"");

	/* Illegal URI characters outside uriCharacters set */
	test_parseDLuri(URI_CONTAINS_ILLEGAL_CHARACTERS, "https://a/01/12312312312333<bad", "");
	test_parseDLuri(URI_CONTAINS_ILLEGAL_CHARACTERS, "https://a/01/12312312312333>bad", "");
	test_parseDLuri(URI_CONTAINS_ILLEGAL_CHARACTERS, "https://a/01/12312312312333{bad", "");
	test_parseDLuri(URI_CONTAINS_ILLEGAL_CHARACTERS, "https://a/01/12312312312333}bad", "");
	test_parseDLuri(URI_CONTAINS_ILLEGAL_CHARACTERS, "https://a/01/12312312312333\\bad", "");
	test_parseDLuri(URI_CONTAINS_ILLEGAL_CHARACTERS, "https://a/01/12312312312333^bad", "");
	test_parseDLuri(URI_CONTAINS_ILLEGAL_CHARACTERS, "https://a/01/12312312312333`bad", "");

	/*
	 * Custom stem
	 *
	 */

	test_parseDLuri(OK,
		"https://a/stem/00/006141411234567890",
		"^00006141411234567890");

	test_parseDLuri(OK,
		"https://a/more/stem/00/006141411234567890",
		"^00006141411234567890");

	test_parseDLuri(OK,					// Fake AI in stem, stop at rightmost key
		"https://a/00/faux/00/006141411234567890",
		"^00006141411234567890");


	/*
	 * Test parsing of convenience alphas. Disabled by default.
	 *
	 */
	test_parseDLuri(NO_GS1_DL_KEYS_FOUND_IN_PATH_INFO, "https://a/gtin/12312312312333", "");
	ctx->permitConvenienceAlphas = true;			// No API so we hack this
	test_parseDLuri(OK, "https://a/gtin/12312312312333", "^0112312312312333");
	test_parseDLuri(OK, "https://a/gtin/12312312312333/ser/ABC123", "^011231231231233321ABC123");
	test_parseDLuri(OK, "https://a/sscc/006141411234567890", "^00006141411234567890");
	test_parseDLuri(NO_GS1_DL_KEYS_FOUND_IN_PATH_INFO, "https://a/zzz/12312312312333", "");	// Alpha not in convenience map
	test_parseDLuri(NO_GS1_DL_KEYS_FOUND_IN_PATH_INFO, "https://a/cps/12312312312333", "");	// Partial prefix of map entry "cpsn"
	ctx->permitConvenienceAlphas = false;			// No API so we hack this

	/*
	 * Test legacy expansion of GTIN-{8,12,13} in AI (01) path component
	 *
	 */
	gs1_encoder_setPermitZeroSuppressedGTINinDLuris(ctx, true);
	test_parseDLuri(OK,					// GTIN-13 -> GTIN-14
		"https://a/01/2112345678900",
		"^0102112345678900");
	gs1_encoder_setPermitZeroSuppressedGTINinDLuris(ctx, false);

	test_parseDLuri(AI_VALUE_IS_TOO_SHORT,
		"https://a/01/2112345678900",
		"");

	gs1_encoder_setPermitZeroSuppressedGTINinDLuris(ctx, true);
	test_parseDLuri(OK,					// GTIN-12 -> GTIN-14
		"https://a/01/416000336108",
		"^0100416000336108");
	gs1_encoder_setPermitZeroSuppressedGTINinDLuris(ctx, false);

	test_parseDLuri(AI_VALUE_IS_TOO_SHORT,
		"https://a/01/416000336108",
		"");

	gs1_encoder_setPermitZeroSuppressedGTINinDLuris(ctx, true);
	test_parseDLuri(OK,					// GTIN-8 -> GTIN-14
		"https://a/01/02345673",
		"^0100000002345673");
	gs1_encoder_setPermitZeroSuppressedGTINinDLuris(ctx, false);

	test_parseDLuri(AI_VALUE_IS_TOO_SHORT,
		"https://a/01/02345673",
		"");

	/*
	 * Same legacy expansion when AI (01) appears as a query parameter is also
	 * gated on the feature flag (not applied unconditionally)
	 *
	 */
	gs1_encoder_setPermitZeroSuppressedGTINinDLuris(ctx, true);
	test_parseDLuri(OK,					// GTIN-13 -> GTIN-14
		"https://a/8004/9520614141234567?01=2112345678900",
		"^80049520614141234567^0102112345678900");
	gs1_encoder_setPermitZeroSuppressedGTINinDLuris(ctx, false);

	test_parseDLuri(AI_VALUE_IS_TOO_SHORT,			// Not expanded without the flag: too short
		"https://a/8004/9520614141234567?01=2112345678900",
		"");

	gs1_encoder_setPermitZeroSuppressedGTINinDLuris(ctx, true);
	test_parseDLuri(OK,					// GTIN-8 -> GTIN-14
		"https://a/8004/9520614141234567?01=02345673",
		"^80049520614141234567^0100000002345673");
	gs1_encoder_setPermitZeroSuppressedGTINinDLuris(ctx, false);

	test_parseDLuri(AI_VALUE_IS_TOO_SHORT,
		"https://a/8004/9520614141234567?01=02345673",
		"");

	test_parseDLuri(OK,					// Full GTIN-14 query parameter unaffected by the flag
		"https://a/8004/9520614141234567?01=09521234543213",
		"^80049520614141234567^0109521234543213");


	test_parseDLuri(OK,
		"https://a/01/12312312312333/22/TEST/10/ABC/21/XYZ",
		"^011231231231233322TEST^10ABC^21XYZ");

	test_parseDLuri(OK,
		"https://a/01/12312312312333/235/TEST",
		"^0112312312312333235TEST");

	test_parseDLuri(OK,
		"https://a/253/1231231231232",
		"^2531231231231232");

	test_parseDLuri(OK,
		"https://a/253/1231231231232TEST5678901234567",
		"^2531231231231232TEST5678901234567");

	test_parseDLuri(AI_VALUE_IS_TOO_LONG,
		"https://a/253/1231231231232TEST56789012345678", "");	// Too long N13 X0..17

	test_parseDLuri(OK,
		"https://a/8018/123456789012345675/8019/123",
		"^8018123456789012345675^8019123");

	test_parseDLuri(NO_GS1_DL_KEYS_FOUND_IN_PATH_INFO,
		"https://a/stem/00/006141411234567890/", ""); 		// Can't end in slash

	test_parseDLuri(OK,
		"https://a/stem/00/006141411234567890?",
		"^00006141411234567890"); 				// Empty query params

	test_parseDLuri(OK,
		"https://a/stem/00/006141411234567890?99=ABC",		// Query params; no FNC1 req after pathinfo
		 "^0000614141123456789099ABC");

	test_parseDLuri(OK,
		"https://a/stem/401/12345678?99=ABC",			// Query params; FNC1 req after pathinfo
		 "^40112345678^99ABC");

	test_parseDLuri(OK,
		"https://a/01/12312312312333?99=ABC&98=XYZ",
		"^011231231231233399ABC^98XYZ");

	test_parseDLuri(AI_VALUE_QUERY_ELEMENT_IN_EMPTY,
		"https://a/01/12312312312333?99=", ""); 		// Empty AI value in query parameter

	test_parseDLuri(UNKNOWN_AI_IN_QUERY_PARAMS,
		"https://a/01/12312312312333?99=ABC&999=faux", "");	// Non-AI, numeric-only query param

	test_parseDLuri(OK,
		"https://a/01/12312312312333?&&&99=ABC&&&&&&98=XYZ&&&",	// Extraneous query param separators
		"^011231231231233399ABC^98XYZ");

	test_parseDLuri(OK,
		"https://a/01/12312312312333?99=ABC&unknown=666&98=XYZ",
		"^011231231231233399ABC^98XYZ");

	test_parseDLuri(OK,
		"https://a/01/12312312312333?unknown=666&99=ABC&98=XYZ",
		"^011231231231233399ABC^98XYZ");

	test_parseDLuri(OK,
		"https://a/01/12312312312333?99=ABC&98=XYZ&unknown=666",
		"^011231231231233399ABC^98XYZ");

	test_parseDLuri(OK,
		"https://a/01/12312312312333?unknown1=555&99=ABC&unknown2=666&98=XYZ&unknown3=777",
		"^011231231231233399ABC^98XYZ");

	test_parseDLuri(OK,
		"https://a/01/12312312312333?99=ABC&singleton&98=XYZ",
		"^011231231231233399ABC^98XYZ");

	test_parseDLuri(OK,
		"https://a/01/12312312312333?singleton&99=ABC&98=XYZ",
		"^011231231231233399ABC^98XYZ");

	test_parseDLuri(OK,
		"https://a/01/12312312312333?99=ABC&98=XYZ&singleton",
		"^011231231231233399ABC^98XYZ");

	test_parseDLuri(OK,
		"https://a/01/12312312312333?singleton1&99=ABC&singleton2&98=XYZ&singleton3",
		"^011231231231233399ABC^98XYZ");

	test_parseDLuri(OK,
		"https://a/01/12312312312333?singleton1&unknown1=555&99=ABC&singleton2&unknown2=6666&98=XYZ&unknown3=777&singleton3",
		"^011231231231233399ABC^98XYZ");

	test_parseDLuri(OK,
		"https://a/01/12312312312333/22/ABC%2d123?99=ABC&98=XYZ%2f987",	// Percent escaped values
		"^011231231231233322ABC-123^99ABC^98XYZ/987");

	test_parseDLuri(OK,
		"https://a/01/12312312312333/22/ABC+123?99=ABC&98=XYZ%2f987",	// "+" means "+" in path info
		"^011231231231233322ABC+123^99ABC^98XYZ/987");

	test_parseDLuri(AI_LINTER_ERROR,
		"https://a/01/12312312312333/22/ABC%2d123?99=ABC&98=XYZ+987",	// "+" means " " in path info
		"");

	test_parseDLuri(OK,							// Empty fragment after path info
		"https://a/01/12312312312333/22/test/10/abc/21/xyz#",
		"^011231231231233322test^10abc^21xyz");

	test_parseDLuri(OK,							// Ignore fragment after path info
		"https://a/01/12312312312333/22/test/10/abc/21/xyz#fragment",
		"^011231231231233322test^10abc^21xyz");

	test_parseDLuri(OK,							// Empty fragment after query info
		"https://a/stem/00/006141411234567890?99=ABC#",
		"^0000614141123456789099ABC");

	test_parseDLuri(OK,							// Ignore fragment after query info
		"https://a/stem/00/006141411234567890?99=ABC#fragment",
		"^0000614141123456789099ABC");


	/*
	 * Examples from DL specification
	 *
	 */

	test_parseDLuri(OK,
		"https://id.gs1.org/01/09520123456788",
		"^0109520123456788");

	gs1_encoder_setPermitZeroSuppressedGTINinDLuris(ctx, true);
	test_parseDLuri(OK,
		"https://brand.example.com/01/9520123456788",
		"^0109520123456788");
	gs1_encoder_setPermitZeroSuppressedGTINinDLuris(ctx, false);

	gs1_encoder_setPermitZeroSuppressedGTINinDLuris(ctx, true);
	test_parseDLuri(OK,
		"https://brand.example.com/some-extra/pathinfo/01/9520123456788",
		"^0109520123456788");
	gs1_encoder_setPermitZeroSuppressedGTINinDLuris(ctx, false);

	test_parseDLuri(OK,
		"https://id.gs1.org/01/09520123456788/22/2A",
		"^0109520123456788222A");

	test_parseDLuri(OK,
		"https://id.gs1.org/01/09520123456788/10/ABC123",
		"^010952012345678810ABC123");

	test_parseDLuri(OK,
		"https://id.gs1.org/01/09520123456788/21/12345",
		"^01095201234567882112345");

	test_parseDLuri(OK,
		"https://id.gs1.org/01/09520123456788/10/ABC1/21/12345?17=180426",
		"^010952012345678810ABC1^2112345^17180426");
	// Specification sorts (17) before (10) and (21):
	//   "^01095201234567881718042610ABC1^2112345"

	test_parseDLuri(OK,
		"https://id.gs1.org/01/09520123456788?3103=000195",
		"^01095201234567883103000195");

	gs1_encoder_setPermitZeroSuppressedGTINinDLuris(ctx, true);
	test_parseDLuri(OK,
		"https://example.com/01/9520123456788?3103=000195&3922=0299&17=201225",
		"^0109520123456788310300019539220299^17201225");
	gs1_encoder_setPermitZeroSuppressedGTINinDLuris(ctx, false);

	test_parseDLuri(OK,
		"https://example.com/01/09520123456788?3103=000195&3922=0299&17=201225",
		"^0109520123456788310300019539220299^17201225");

	gs1_encoder_setPermitZeroSuppressedGTINinDLuris(ctx, true);
	test_parseDLuri(OK,
		"https://example.com/01/9520123456788?3103=000195&3922=0299&17=201225",
		"^0109520123456788310300019539220299^17201225");
	gs1_encoder_setPermitZeroSuppressedGTINinDLuris(ctx, false);

	test_parseDLuri(OK,
		"https://example.com/01/09520123456788?3103=000195&3922=0299&17=201225",
		"^0109520123456788310300019539220299^17201225");

	gs1_encoder_setPermitZeroSuppressedGTINinDLuris(ctx, true);
	test_parseDLuri(OK,
		"https://id.gs1.org/01/9520123456788?3103=000195&3922=0299&17=201225",
		"^0109520123456788310300019539220299^17201225");
	gs1_encoder_setPermitZeroSuppressedGTINinDLuris(ctx, false);

	test_parseDLuri(OK,
		"https://id.gs1.org/01/09520123456788?3103=000195&3922=0299&17=201225",
		"^0109520123456788310300019539220299^17201225");

	gs1_encoder_setPermitZeroSuppressedGTINinDLuris(ctx, true);
	test_parseDLuri(OK,
		"https://id.gs1.org/01/9520123456788?17=201225&3103=000195&3922=0299",
		"^010952012345678817201225310300019539220299");
	gs1_encoder_setPermitZeroSuppressedGTINinDLuris(ctx, false);

	test_parseDLuri(OK,
		"https://id.gs1.org/01/09520123456788?17=201225&3103=000195&3922=0299",
		"^010952012345678817201225310300019539220299");

	test_parseDLuri(OK,
		"https://id.gs1.org/00/952012345678912345",
		"^00952012345678912345");

	test_parseDLuri(OK,
		"https://id.gs1.org/00/952012345678912345?02=09520123456788&37=25&10=ABC123",
		"^0095201234567891234502095201234567883725^10ABC123");

	test_parseDLuri(OK,
		"https://id.gs1.org/414/9520123456788",
		"^4149520123456788");

	test_parseDLuri(OK,
		"https://id.gs1.org/414/9520123456788/254/32a%2Fb",
		"^414952012345678825432a/b");

	// Second primary key (GTIN) carried as a query parameter data attribute
	test_parseDLuri(OK,
		"https://example.com/8004/9520614141234567?01=09520123456788",
		"^80049520614141234567^0109520123456788");

	// AI in query params that should be in the path info
	test_parseDLuri(AI_SHOULD_BE_IN_PATH_INFO,
		"https://example.com/01/09520123456788?10=ABC123",
		"");

	// This is fine because we chose an alternate key qualifier
	test_parseDLuri(OK,
		"https://id.gs1.org/01/09520123456788/235/XYZ?10=ABC123",
		"^0109520123456788235XYZ^10ABC123");

	// Forbid duplicate AIs
	test_parseDLuri(DUPLICATE_AI,
		"https://id.gs1.org/01/09520123456788/10/ABC123?99=XYZ789&01=09520123456788",
		"");

	test_parseDLuri(DUPLICATE_AI,
		"https://id.gs1.org/01/09520123456788/10/ABC123?99=XYZ789&10=ABC123",
		"");

	test_parseDLuri(DUPLICATE_AI,
		"https://id.gs1.org/01/09520123456788/10/ABC123?99=XYZ789&99=XYZ789",
		"");

	// Examples with unknown AIs, not permitted
	test_parseDLuri(NO_GS1_DL_KEYS_FOUND_IN_PATH_INFO,
		"https://example.com/01/09520123456788/89/ABC123?99=XYZ",
		"");

	test_parseDLuri(UNKNOWN_AI_IN_QUERY_PARAMS,
		"https://example.com/01/09520123456788?99=XYZ&89=ABC123",
		"");

	// Examples with unknown AIs
	gs1_encoder_setPermitUnknownAIs(ctx, true);
	test_parseDLuri(AI_IS_NOT_VALID_DATA_ATTRIBUTE,						// Unknown AIs are not permitted data attributes
		"https://example.com/01/09520123456788?99=XYZ&89=ABC123",
		"");
	gs1_encoder_setValidationEnabled(ctx, gs1_encoder_vUNKNOWN_AI_NOT_DL_ATTR, false);	// ... unless when explicitly permitted
	test_parseDLuri(OK,
		"https://example.com/01/09520123456788?99=XYZ&89=ABC123",
		"^010952012345678899XYZ^89ABC123");
	test_parseDLuri(DUPLICATE_AI,								// Unknown AIs sharing a prefix
		"https://example.com/01/09520123456788?041=X&0414=Y&041=Z",
		"");
	gs1_encoder_setValidationEnabled(ctx, gs1_encoder_vUNKNOWN_AI_NOT_DL_ATTR, true);
	gs1_encoder_setPermitUnknownAIs(ctx, false);


	/* Empty AI value in DL path element */
	test_parseDLuri(NO_GS1_DL_KEYS_FOUND_IN_PATH_INFO, "https://a/01//12312312312333", "");

	/* Percent-encoded null in DL path value */
	test_parseDLuri(DECODED_AI_FROM_DL_PATH_INFO_CONTAINS_ILLEGAL_NULL, "https://a/01/1231231231233%003", "");

	/* Percent-encoded null in DL query value */
	test_parseDLuri(DECODED_AI_VALUE_FROM_QUERY_PARAMS_CONTAINS_ILLEGAL_NULL, "https://a/01/12312312312333?99=ABC%00DEF", "");

	/* "+" in DL query value decodes to space, which is not CSET 82 ("+" is) */
	test_parseDLuri(AI_LINTER_ERROR, "https://a/01/12312312312333?99=A+B", "");

	/* "+" in DL path value remains literal */
	test_parseDLuri(OK, "https://a/01/12312312312333/10/A+B", "^011231231231233310A+B");

	/* Invalid percent-escape in DL path value is retained literally */
	test_parseDLuri(OK, "https://a/01/12312312312333/10/A%4gB", "^011231231231233310A%4gB");


#if MAX_DATA >= 31 + MAX_AI_VALUE_LEN + 1	// "https://a/01/12312312312333?99=" then the value
	/*
	 *  MAX_AI_VALUE_LEN boundary: AI (99) accepts X..90 in query
	 *
	 */
	{
		char dlbuf[512] = {0};
		static char outbuf[MAX_DATA+1];
		char *p;
		int j;

		// Build DL URI with AI (01) in path and AI (99) with 90-char value in query
		p = dlbuf;
		strcpy(p, "https://a/01/12312312312333?99=");
		p += strlen(p);
		for (j = 0; j < 90; j++)
			*p++ = 'A';
		*p = '\0';

		ctx->numAIs = 0;
		ctx->numSortedAIs = 0;
		TEST_CHECK(gs1_parseDLuri(ctx, dlbuf, outbuf));		// Exactly 90 chars

		// 91-char value should fail
		*p++ = 'A';
		*p = '\0';
		ctx->numAIs = 0;
		ctx->numSortedAIs = 0;
		TEST_CHECK(!gs1_parseDLuri(ctx, dlbuf, outbuf));	// 91 chars, too long
		TEST_CHECK(ctx->err == gs1_encoder_eAI_VALUE_IS_TOO_LONG);
	}
#endif


	/*
	 *  MAX_AIS boundary in query parameters: enough (99)= query AIs to push
	 *  total AI count past MAX_AIS during parse. The dup check is bypassed
	 *  because TOO_MANY_AIS fails the parser before validation runs.
	 *
	 */
#if MAX_DATA >= 28 + 6 * MAX_AIS - 1	// "https://a/01/12312312312333?" then "99=XY" joined by "&"
	{
		char dlbuf[1024] = {0};
		static char outbuf[MAX_DATA+1];
		char *p;
		int j;

		// Build DL URI with AI (01) in path; then MAX_AIS (99)= query AIs.
		// The first MAX_AIS-1 query AIs are stored (numAIs becomes MAX_AIS),
		// and the MAX_AIS-th query AI fails the >= MAX_AIS cap check at parse.
		p = dlbuf;
		strcpy(p, "https://a/01/12312312312333?");
		p += strlen(p);
		for (j = 0; j < MAX_AIS; j++) {
			if (j > 0) *p++ = '&';
			*p++ = '9'; *p++ = '9'; *p++ = '=';
			*p++ = 'A' + (char)(j / 26);
			*p++ = 'A' + (char)(j % 26);
		}
		*p = '\0';

		ctx->numAIs = 0;
		ctx->numSortedAIs = 0;
		TEST_CHECK(!gs1_parseDLuri(ctx, dlbuf, outbuf));
		TEST_CHECK(ctx->err == gs1_encoder_eTOO_MANY_AIS);
		TEST_MSG("Err: %s", ctx->errMsg);
		TEST_CHECK(strstr(ctx->errMsg, "Too many AIs") != NULL);
		TEST_MSG("Expected TOO_MANY_AIS, got: %s", ctx->errMsg);
	}
#endif


	/*
	 *  MAX_AIS boundary via ignored (non-AI) query parameters
	 *
	 */
#if MAX_DATA >= 28 + 3 * MAX_AIS - 1	// "https://a/01/12312312312333?" then "XY" joined by "&"
	{
		char dlbuf[1024] = {0};
		static char outbuf[MAX_DATA+1];
		char *p;
		int j;

		p = dlbuf;
		strcpy(p, "https://a/01/12312312312333?");
		p += strlen(p);
		for (j = 0; j < MAX_AIS; j++) {
			if (j > 0) *p++ = '&';
			*p++ = 'A' + (char)(j / 26);
			*p++ = 'A' + (char)(j % 26);
		}
		*p = '\0';

		ctx->numAIs = 0;
		ctx->numSortedAIs = 0;
		TEST_CHECK(!gs1_parseDLuri(ctx, dlbuf, outbuf));
		TEST_CHECK(ctx->err == gs1_encoder_eTOO_MANY_AIS);
		TEST_MSG("Err: %s", ctx->errMsg);
	}
#endif


	/*
	 *  Empty AI value in DL path element during forward processing
	 *
	 */
	test_parseDLuri(AI_VALUE_PATH_ELEMENT_IS_EMPTY, "https://a/01/12312312312333/10/", "");

	/*
	 *  Invalid key-qualifier sequence in DL path
	 *
	 */
	test_parseDLuri(INVALID_KEY_QUALIFIER_SEQUENCE, "https://a/01/12312312312333/99/ABC", "");


#undef test_parseDLuri

	gs1_encoder_free(ctx);

}


static void do_test_URIunescape(const char* const file, const int line, const char* const in, const char* const expect_path, const char* const expect_query) {

	char out[MAX_AI_VALUE_LEN+1];
	char casename[256];

	snprintf(casename, sizeof(casename), "%s:%d: %s => %s | %s", file, line, in, expect_path, expect_query);
	TEST_CASE(casename);

	TEST_CHECK(URIunescape(out, sizeof(out)-1, in, strlen(in), false) == (ptrdiff_t)strlen(expect_path));
	TEST_CHECK(strcmp(out, expect_path) == 0);
	TEST_MSG("Given: %s; Got: %s; Expected query component: %s", in, out, expect_path);

	TEST_CHECK(URIunescape(out, sizeof(out)-1, in, strlen(in), true) == (ptrdiff_t)strlen(expect_query));
	TEST_CHECK(strcmp(out, expect_query) == 0);
	TEST_MSG("Given: %s; Got: %s; Expected path component: %s", in, out, expect_query);

}


void test_dl_URIunescape(void) {

	char out[MAX_AI_VALUE_LEN+1];

#define test_URIunescape(i, p, q) do {				\
	do_test_URIunescape(__FILE__, __LINE__, i, p, q);	\
} while (0)

	test_URIunescape("", "", "");
	test_URIunescape("test", "test", "test");
	test_URIunescape("+", "+", " ");				// "+" means space in query info
	test_URIunescape("%20", " ", " ");
	test_URIunescape("%20AB", " AB", " AB");
	test_URIunescape("A%20B", "A B", "A B");
	test_URIunescape("AB%20", "AB ", "AB ");
	test_URIunescape("ABC%2", "ABC%2", "ABC%2");			// Off end
	test_URIunescape("ABCD%", "ABCD%", "ABCD%");
	test_URIunescape("A%20%20B", "A  B",  "A  B");			// Run together
	test_URIunescape("A%01B", "A" "\x01" "B", "A" "\x01" "B");	// "Minima", we check \0 below
	test_URIunescape("A%ffB", "A" "\xFF" "B", "A" "\xFF" "B");	// Maxima
	test_URIunescape("A%FfB", "A" "\xFF" "B", "A" "\xFF" "B");	// Case mixing
	test_URIunescape("A%fFB", "A" "\xFF" "B", "A" "\xFF" "B");	// Case mixing
	test_URIunescape("A%FFB", "A" "\xFF" "B", "A" "\xFF" "B");	// Case mixing
	test_URIunescape("A%4FB", "AOB", "AOB");
	test_URIunescape("A%4fB", "AOB", "AOB");
	test_URIunescape("%2B", "+", "+");				// Encoded "+" is literal, not a space
	test_URIunescape("A%4gB", "A%4gB", "A%4gB");			// Non hex digit
	test_URIunescape("A%4GB", "A%4GB", "A%4GB");			// Non hex digit
	test_URIunescape("A%g4B", "A%g4B", "A%g4B");			// Non hex digit
	test_URIunescape("A%G4B", "A%G4B", "A%G4B");			// Non hex digit

	// Check that \0 is trapped as an illegal character
	TEST_CHECK(URIunescape(out, MAX_AI_VALUE_LEN, "A%00B", 5, false) == 0);

	// Truncated input
	TEST_CHECK(URIunescape(out, MAX_AI_VALUE_LEN, "ABCD", 2, false) == 2);
	TEST_CHECK(memcmp(out, "AB", 3) == 0);				// Includes \0

	// Lone '%' must not read past inlen
	TEST_CHECK(URIunescape(out, MAX_AI_VALUE_LEN, "%41", 1, false) == 1);
	TEST_CHECK(memcmp(out, "%", 2) == 0);				// Includes \0

	// Truncated escape stays literal
	TEST_CHECK(URIunescape(out, MAX_AI_VALUE_LEN, "%4", 2, false) == 2);
	TEST_CHECK(memcmp(out, "%4", 3) == 0);				// Includes \0

	// Truncated output
	TEST_CHECK(URIunescape(out, 2, "ABCD", 4, false) == -1);

	TEST_CHECK(URIunescape(out, 1, "ABCD", 4, false) == -1);

	TEST_CHECK(URIunescape(out, 0, "ABCD", 4, false) == -1);
	TEST_CHECK(memcmp(out, "", 1) == 0);				// Includes \0

#undef test_URIunescape

}


static void do_test_URIescape(const char* const file, const int line, const char* const in, const char* const expect_path, const char* const expect_query) {

	char out[MAX_AI_VALUE_LEN*3+1];
	char casename[256];

	snprintf(casename, sizeof(casename), "%s:%d: %s => %s | %s", file, line, in, expect_path, expect_query);
	TEST_CASE(casename);

	TEST_CHECK(URIescape(out, sizeof(out)-1, in, strlen(in), false) == (ptrdiff_t)strlen(expect_path));
	TEST_CHECK(strcmp(out, expect_path) == 0);
	TEST_MSG("Given: %s; Got: %s; Expected path component: %s", in, out, expect_path);

	TEST_CHECK(URIescape(out, sizeof(out)-1, in, strlen(in), true) == (ptrdiff_t)strlen(expect_query));
	TEST_CHECK(strcmp(out, expect_query) == 0);
	TEST_MSG("Given: %s; Got: %s; Expected query component: %s", in, out, expect_query);

}

void test_dl_URIescape(void) {

	char out[MAX_AI_VALUE_LEN*3+1];

#define test_URIescape(i, p, q) do {				\
	do_test_URIescape(__FILE__, __LINE__, i, p, q);		\
} while (0)

	// Reserved characters that do not need escaping
	test_URIescape("ABCDEFGHIJKLMNOPQRSTUVWXYZ", "ABCDEFGHIJKLMNOPQRSTUVWXYZ", "ABCDEFGHIJKLMNOPQRSTUVWXYZ");
	test_URIescape("abcdefghijklmnopqrstuvwxyz", "abcdefghijklmnopqrstuvwxyz", "abcdefghijklmnopqrstuvwxyz");
	test_URIescape("0123456789-._~", "0123456789-._~", "0123456789-._~");

	// Other characters that may appear in AIs that must be escaped
	test_URIescape("!\"#%&'()*+,/:;<=>?", "%21%22%23%25%26%27%28%29%2A%2B%2C%2F%3A%3B%3C%3D%3E%3F", "%21%22%23%25%26%27%28%29%2A%2B%2C%2F%3A%3B%3C%3D%3E%3F");
	test_URIescape("A\xFF" "B", "A%FFB", "A%FFB");			// High-bit byte

	test_URIescape("", "", "");
	test_URIescape("test", "test", "test");
	test_URIescape(" ", "%20", "+");
	test_URIescape(" AB", "%20AB", "+AB");
	test_URIescape("A B", "A%20B", "A+B");
	test_URIescape("AB ", "AB%20", "AB+");
	test_URIescape("A  B", "A%20%20B", "A++B");			// Run together

	// Truncated input
	TEST_CHECK(URIescape(out, MAX_AI_VALUE_LEN, "ABCD", 2, false) == 2);
	TEST_CHECK(memcmp(out, "AB", 3) == 0);			// Includes \0

	// Truncated output
	TEST_CHECK(URIescape(out, 2, "ABCD", 4, false) == -1);

	TEST_CHECK(URIescape(out, 5, "A!B", 3, false) == 5);
	TEST_CHECK(memcmp(out, "A%21B", 6) == 0);		// Includes \0

	TEST_CHECK(URIescape(out, 4, "A!B", 3, false) == -1);

	TEST_CHECK(URIescape(out, 3, "A!B", 3, false) == -1);

	TEST_CHECK(URIescape(out, 2, "A!B", 3, false) == -1);

	TEST_CHECK(URIescape(out, 1, "A!B", 3, false) == -1);

	TEST_CHECK(URIescape(out, 0, "A!B", 3, false) == -1);
	TEST_CHECK(memcmp(out, "", 1) == 0);			// Includes \0

#undef test_URIescape

}


void test_dl_testValidateDLpathAIseq(void) {

	const char seq[][MAX_AIS][MAX_AI_LEN+1] = {

		// SSCC
		{ "00" },

		// GTIN; qualifiers 22, 10, 21
		{ "01" },
		{ "01", "21" },
		{ "01", "10" },
		{ "01", "10", "21" },
		{ "01", "22" },
		{ "01", "22", "21" },
		{ "01", "22", "10" },
		{ "01", "22", "10", "21" },

		// GTIN; qualifiers 235
		{ "01" },
		{ "01", "235" },

		// GDTI
		{ "253" },

		// GCN
		{ "255" },

		// GINC
		{ "401" },

		// GSIN
		{ "402" },

		// LOC NO.; qualifiers 254
		{ "414" },
		{ "414", "254" },

		// LOC NO.; qualifiers 7040
		{ "414" },
		{ "414", "7040" },

		// PARTY; qualifiers 7040
		{ "417" },
		{ "417", "7040" },

		// GRAI
		{ "8003" },

		// GIAI; qualifiers 7040
		{ "8004" },
		{ "8004", "7040" },

		// ITIP; qualifiers 22, 10, 21
		{ "8006" },
		{ "8006", "21" },
		{ "8006", "10" },
		{ "8006", "10", "21" },
		{ "8006", "22" },
		{ "8006", "22", "21" },
		{ "8006", "22", "10" },
		{ "8006", "22", "10", "21" },

		// CPID; qualifiers=8011
		{ "8010" },
		{ "8010", "8011" },

		// GMN
		{ "8013" },

		// GSRN - PROVIDER; qualifiers=8019
		{ "8017" },
		{ "8017", "8019" },

		// GSRN - RECIPIENT; qualifiers=8019
		{ "8018" },
		{ "8018", "8019" },

	};

	size_t i;

	gs1_encoder* ctx;
	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

	for (i = 0; i < SIZEOF_ARRAY(seq); i++) {
		int num, n;
		char casename[256] = { 0 };
		char *p;

		for (num = 0, p = casename; *seq[i][num]; num++, p += n) {
			n = snprintf(p, sizeof(casename) - (size_t)(p - casename), "%s%s", num ? " " : "", seq[i][num]);
			assert(n >= 0 || n < (int)(sizeof(casename) - (size_t)(p - casename)));
		}
		assert(num > 0);		// Every case has at least one AI
		TEST_CASE(casename);

		TEST_CHECK(isValidDLpathAIseq(ctx, seq[i], num));
	}

	gs1_encoder_free(ctx);

}


static void do_test_testGenerateDLuri(gs1_encoder* const ctx, const char* const file, const int line, const gs1_encoder_err_t expect_err, const char* const stem, const char* const aiData, const char* const expect) {

	const bool should_succeed = expect_err == gs1_encoder_eNO_ERROR;
	char out[256];
	char casename[256];
	const char *uri;
	bool ret;

	strcpy(casename, aiData);
	snprintf(casename, sizeof(casename), "%s:%d: %s", file, line, aiData);
	TEST_CASE(casename);

	ctx->numAIs = 0;
	ctx->numSortedAIs = 0;
	TEST_CHECK((ret = gs1_parseAIdata(ctx, aiData, strlen(aiData), out, sizeof(out)-1)) == true);
	TEST_MSG("Parse failed for non-pair validation reasons. Err: %s", ctx->errMsg);
	if (!ret)
		return;

	if (!should_succeed) {
		TEST_CHECK(gs1_generateDLuri(ctx, stem) == NULL);
		TEST_CHECK(ctx->err == expect_err);
		TEST_MSG("Given: %s; Expected err: %d; Got err: %d (%s)", aiData, expect_err, ctx->err, ctx->errMsg);
		return;
	}

	TEST_CHECK((uri = gs1_generateDLuri(ctx, stem)) != NULL);
	TEST_MSG("Expected success. Got error: %s", ctx->errMsg);

	if (!uri)
		return;  // LCOV_EXCL_LINE: only fires on the TEST_CHECK failure above

	TEST_CHECK(strcmp(uri, expect) == 0);
	TEST_MSG("Expected: '%s'. Got: '%s'", expect, uri);

}

void test_dl_generateDLuri(void) {

	gs1_encoder* ctx;
	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

#define test_testGenerateDLuri(err, t, d, e) do {						\
	do_test_testGenerateDLuri(ctx, __FILE__, __LINE__, gs1_encoder_e##err, t, d, e);	\
} while (0)

	test_testGenerateDLuri(OK, NULL, "(01)12312312312326(21)abc123", "https://id.gs1.org/01/12312312312326/21/abc123");	// Canonical
	test_testGenerateDLuri(OK, "https://example.com", "(01)12312312312326(21)abc123", "https://example.com/01/12312312312326/21/abc123");
	test_testGenerateDLuri(OK, "https://example.com", "(01)12312312312326(22)ABC(10)DEF(21)GHI", "https://example.com/01/12312312312326/22/ABC/10/DEF/21/GHI");
	test_testGenerateDLuri(OK, "https://example.com", "(01)12312312312326(22)ABC(10)DEF(21)GHI(95)INT", "https://example.com/01/12312312312326/22/ABC/10/DEF/21/GHI?95=INT");
	test_testGenerateDLuri(OK, "https://example.com", "(21)XYZ(01)12312312312333(10)ABC123(99)XYZ", "https://example.com/01/12312312312333/10/ABC123/21/XYZ?99=XYZ");

	/* No primary key AI: cannot generate DL URI */
	test_testGenerateDLuri(CANNOT_CREATE_DL_URI_WITHOUT_PRIMARY_KEY_AI, "https://example.com", "(99)XYZ789", "");

	/*
	 * "+" represents space in query info but not path components
	 *
	 */
	test_testGenerateDLuri(OK, "https://example.com", "(01)12312312312333(10)ABC+123(99)XYZ+QWERTY", "https://example.com/01/12312312312333/10/ABC%2B123?99=XYZ%2BQWERTY");

	/*
	 * Multiple candidate primary keys; first should be chosen and
	 * subsequent ones relegated to attributes.
	 *
	 */
	test_testGenerateDLuri(OK, "https://example.com", "(8017)795260646688514634(99)000001(253)9526064000028000001", "https://example.com/8017/795260646688514634?99=000001&253=9526064000028000001");
	test_testGenerateDLuri(OK, "https://example.com", "(253)9526064000028000001(99)000001(8017)795260646688514634", "https://example.com/253/9526064000028000001?99=000001&8017=795260646688514634");
	test_testGenerateDLuri(OK, "https://example.com", "(98)ABC(253)9526064000028000001(99)000001(8017)795260646688514634", "https://example.com/253/9526064000028000001?98=ABC&99=000001&8017=795260646688514634");
	test_testGenerateDLuri(OK, "https://example.com", "(253)9526064000028000001(99)000001(01)12312312312326(10)DEF(95)INT", "https://example.com/253/9526064000028000001?01=12312312312326&99=000001&10=DEF&95=INT");

	/*
	 * Duplicate AIs in element data
	 *
	 */
	test_testGenerateDLuri(OK, "https://example.com", "(01)12312312312326(01)12312312312326(10)ABC123(99)XYZ789", "https://example.com/01/12312312312326/10/ABC123?99=XYZ789");
	test_testGenerateDLuri(OK, "https://example.com", "(01)12312312312326(10)ABC123(10)ABC123(99)XYZ789", "https://example.com/01/12312312312326/10/ABC123?99=XYZ789");
	test_testGenerateDLuri(OK, "https://example.com", "(01)12312312312326(10)ABC123(99)XYZ789(99)XYZ789", "https://example.com/01/12312312312326/10/ABC123?99=XYZ789");
	test_testGenerateDLuri(OK, "https://example.com", "(8010)0200(3133)333333(3300)000000(99)57(3133)333333(3300)000000(01)04065093955756(10)0(3133)333333(3300)000000(01)04065093955756","https://example.com/8010/0200?3133=333333&3300=000000&01=04065093955756&99=57&10=0");


	/*
	 * AI data containing invalid DL URI data attributes
	 *
	 */
	test_testGenerateDLuri(AI_IS_NOT_VALID_DATA_ATTRIBUTE, "https://example.com", "(01)12312312312326(99)000001(8200)http://example.com(95)INT","");	// (8200) is invalid as a data attribute
	test_testGenerateDLuri(AI_IS_NOT_VALID_DATA_ATTRIBUTE, "https://example.com", "(01)12312312312326(235)TPX9526064(99)000001(22)ABC(95)INT","");		// (235) used as qualifier for (01), therefore (22) is invalid as a data attribute
	test_testGenerateDLuri(AI_IS_NOT_VALID_DATA_ATTRIBUTE, "https://example.com", "(01)12312312312326(22)ABC(10)DEF(99)000001(235)TPX9526064(95)INT","");	// (22)+(10) are qualifiers for (01), therefore (235) is invalid as a data attribute

	/*
	 * AI data containing unknown AIs
	 *
	 */
	gs1_encoder_setPermitUnknownAIs(ctx, true);
	test_testGenerateDLuri(AI_IS_NOT_VALID_DATA_ATTRIBUTE, "https://example.com", "(01)12312312312326(99)000001(89)XXX(95)INT","");	// Unknown AIs not permitted as DL URI data attributes...

	gs1_encoder_setValidationEnabled(ctx, gs1_encoder_vUNKNOWN_AI_NOT_DL_ATTR, false);				// ... unless when explicitly permitted
	test_testGenerateDLuri(OK, "https://example.com", "(01)12312312312326(99)000001(89)XXX(95)INT","https://example.com/01/12312312312326?99=000001&89=XXX&95=INT");
	test_testGenerateDLuri(OK, "https://example.com", "(01)12312312312326(0710)X(710)Y","https://example.com/01/12312312312326?0710=X&710=Y");	// Equal in value, but distinct AIs
	test_testGenerateDLuri(OK, "https://example.com", "(01)12312312312326(710)Y(0710)X","https://example.com/01/12312312312326?710=Y&0710=X");
	gs1_encoder_setValidationEnabled(ctx, gs1_encoder_vUNKNOWN_AI_NOT_DL_ATTR, true);
	gs1_encoder_setPermitUnknownAIs(ctx, false);

	/*
	 *  The following will not render from regular AI data due to
	 *  /01/../10/.. path chosen, but (235) is not a valid attribute...
	 *
	 */
	test_testGenerateDLuri(AI_IS_NOT_VALID_DATA_ATTRIBUTE, "https://example.com", "(01)12312312312326(235)ABC(10)DEF","");

	/*
	 *  ... but it will render from a given DL URI which provides path info
	 *  order causing /01/../235/..?10=... to be the chosen form
	 *
	 */
	{
		const char *uri;

		TEST_CASE("DL URI, having path order: https://example.com/01/12312312312326/235/ABC?10=DEF");
		TEST_CHECK(gs1_encoder_setDataStr(ctx, "https://example.com/01/12312312312326/235/ABC?10=DEF") == true);
		TEST_MSG("Parse failed for non-pair validation reasons. Err: %s", ctx->errMsg);
		TEST_CHECK((uri = gs1_generateDLuri(ctx, "https://example.com")) != NULL);
		if (uri) {
			const char *expect = "https://example.com/01/12312312312326/235/ABC?10=DEF";

			TEST_MSG("Expected success. Got error: %s", ctx->errMsg);
			TEST_CHECK(strcmp(uri, expect) == 0);
			TEST_MSG("Expected: '%s'. Got: '%s'", expect, uri);
		}
	}

	/*
	 *  Stem with trailing slash: should be trimmed
	 *
	 */
	test_testGenerateDLuri(OK, "https://example.com/", "(01)12312312312326", "https://example.com/01/12312312312326");

	/*
	 *  Composite data (ccsep before primary key AI): line 1040
	 *
	 */
	{
		const char *uri;

		TEST_CASE("Composite with ccsep before pkey in AI list");
		TEST_CHECK(gs1_encoder_setDataStr(ctx, "^99ABC|^0112312312312333^10DEF") == true);
		TEST_MSG("Parse failed. Err: %s", ctx->errMsg);
		TEST_CHECK((uri = gs1_generateDLuri(ctx, "https://example.com")) != NULL);
		if (uri) {
			TEST_CHECK(strcmp(uri, "https://example.com/01/12312312312333/10/DEF?99=ABC") == 0);
			TEST_MSG("Got: '%s'", uri);
		}
	}

#undef test_testGenerateDLuri

	// Sweep stem lengths across the buffer boundary to exercise every overflow guard
	{
		static const char *const datasets[] = {
			"(01)12312312312326",			// Path only
			"(01)12312312312326(99)123456",		// Path and query attribute
		};
		const size_t cap = sizeof(ctx->outStr);
		char stembuf[SIZEOF_FIELD(struct gs1_encoder, outStr) + 16];
		size_t d;

		for (d = 0; d < sizeof(datasets) / sizeof(datasets[0]); d++) {
			bool saw_ok = false, saw_toolong = false;
			size_t len;

			TEST_CASE(datasets[d]);
			TEST_CHECK(gs1_encoder_setAIdataStr(ctx, datasets[d]) == true);

			for (len = cap - 40; len <= cap + 4; len++) {
				const char *uri;

				memset(stembuf, 'a', sizeof(stembuf));	// Init whole buffer for MSan
				memcpy(stembuf, "https://", 8);
				stembuf[len] = '\0';			// Stem of exactly len chars
				uri = gs1_generateDLuri(ctx, stembuf);

				if (uri) {
					saw_ok = true;
				} else {
					saw_toolong = true;
					TEST_CHECK(ctx->err == gs1_encoder_eDL_URI_TOO_LONG);
					TEST_MSG("stem len %zu gave: %s", len, ctx->errMsg);
				}
			}

			TEST_CHECK(saw_ok && saw_toolong);	// Boundary actually crossed
		}
	}

	/* An empty stem must not read before the start of the output buffer */
	{
		const char *uri;

		TEST_CASE("Empty stem");
		TEST_CHECK(gs1_encoder_setAIdataStr(ctx, "(01)12312312312326") == true);
		TEST_CHECK((uri = gs1_generateDLuri(ctx, "")) != NULL);
		if (uri)
			TEST_CHECK(strcmp(uri, "/01/12312312312326") == 0);
	}

	gs1_encoder_free(ctx);

}


#ifndef EXCLUDE_SYNTAX_DICTIONARY_LOADER

void test_dl_allocFailures(void) {

	gs1_encoder* ctx;
	int i;

	TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
	assert(ctx);

	/*
	 *  Allocation sequence for gs1_populateDLkeyQualifiers:
	 *    1: dlKeyQualifiers initial malloc
	 *    2: first malloc for key
	 *    3: first q_new malloc for qualifier combo
	 *    ...
	 *
	 */

	/*
	 *  Alloc 1: dlKeyQualifiers initial malloc failure
	 *
	 */
	gs1_freeDLkeyQualifiers(ctx);
	test_alloc_fail_at = 1;
	TEST_CHECK(gs1_populateDLkeyQualifiers(ctx) == false);
	TEST_CHECK(ctx->err == gs1_encoder_eFAILED_TO_MALLOC_FOR_KEY_QUALIFIERS);
	test_alloc_fail_at = 0;

	/*
	 *  Allocs 2..5: exercise progressively later allocation failures
	 *  in addDLkeyQualifiers (realloc, key malloc, qualifier
	 *  combo malloc)
	 *
	 */
	for (i = 2; i <= 5; i++) {
		gs1_freeDLkeyQualifiers(ctx);
		test_alloc_fail_at = i;
		TEST_CHECK(gs1_populateDLkeyQualifiers(ctx) == false);
		TEST_CHECK(ctx->err == gs1_encoder_eFAILED_TO_MALLOC_FOR_KEY_QUALIFIERS ||
			   ctx->err == gs1_encoder_eFAILED_TO_REALLOC_FOR_KEY_QUALIFIERS);
		test_alloc_fail_at = 0;
	}

	// Restore valid state for cleanup
	gs1_freeDLkeyQualifiers(ctx);
	TEST_CHECK(gs1_populateDLkeyQualifiers(ctx) == true);

	gs1_encoder_free(ctx);

}


#ifndef EXCLUDE_EMBEDDED_AI_TABLE

void test_dl_embeddedKeyQualifiers(void) {

	gs1_encoder *ctx;
	const char *const *embedded;
	int num, i;

	TEST_ASSERT((ctx = gs1_encoder_init_ex(NULL, NULL)) != NULL);	// Embedded table
	assert(ctx);
	embedded = ctx->dlKeyQualifiers;
	num = ctx->numDLkeyQualifiers;
	TEST_CHECK(ctx->dlKeyQualifiersOwned == NULL);

	// The list precomputed by build-embedded-ai-table.pl matches one built from the embedded table
	TEST_ASSERT(gs1_populateDLkeyQualifiers(ctx));
	TEST_CHECK(ctx->numDLkeyQualifiers == num);
	for (i = 0; i < num && i < ctx->numDLkeyQualifiers; i++) {
		TEST_CHECK(strcmp(ctx->dlKeyQualifiers[i], embedded[i]) == 0);
		TEST_MSG("Entry %d: built '%s'; precomputed '%s'", i, ctx->dlKeyQualifiers[i], embedded[i]);
	}

	gs1_encoder_free(ctx);

}

#endif  /* EXCLUDE_EMBEDDED_AI_TABLE */


void test_dl_keyQualifierLimit(void) {

	const char* const path = "test-syndict-dlpkey.txt";
	FILE *fp;
	gs1_encoder *ctx;

	// A dlpkey sequence at the qualifier cap is accepted: the custom AI works
	fp = fopen(path, "wb");
	TEST_ASSERT(fp != NULL);
	if (!fp) return;
	fputs("8888  ?  N4  dlpkey=10,11,12,13,14  # T\n", fp);		// 5 qualifiers
	fclose(fp);
	{
		gs1_encoder_init_opts_t opts = { .struct_size = sizeof(opts), .syntaxDictionary = path };
		TEST_ASSERT((ctx = gs1_encoder_init_ex(NULL, &opts)) != NULL);
		TEST_CHECK(gs1_encoder_setAIdataStr(ctx, "(8888)1234"));
		gs1_encoder_free(ctx);
	}

#ifndef EXCLUDE_EMBEDDED_AI_TABLE
	// One qualifier over the cap is rejected (no 2^n blow-up): load falls back
	// to the embedded table, so the custom AI is no longer known
	fp = fopen(path, "wb");
	TEST_ASSERT(fp != NULL);
	if (!fp) return;
	fputs("8888  ?  N4  dlpkey=10,11,12,13,14,15  # T\n", fp);	// 6 qualifiers
	fclose(fp);
	{
		gs1_encoder_init_status_t status;
		gs1_encoder_init_opts_t opts = { .struct_size = sizeof(opts), .syntaxDictionary = path,
						 .flags = gs1_encoder_iFALLBACK_ON_SYNDICT_ERROR, .status = &status };
		TEST_ASSERT((ctx = gs1_encoder_init_ex(NULL, &opts)) != NULL);
		TEST_CHECK(status == GS1_ENCODERS_INIT_FALLBACK_TO_EMBEDDED_TABLE);
		TEST_CHECK(!gs1_encoder_setAIdataStr(ctx, "(8888)1234"));
		TEST_CHECK(ctx->err == gs1_encoder_eAI_UNRECOGNISED);
		gs1_encoder_free(ctx);
	}
#endif  /* EXCLUDE_EMBEDDED_AI_TABLE */

	remove(path);

}

void test_dl_rangedAIs(void) {

	const char* const path = "test-syndict-ranges.txt";
	gs1_encoder_init_opts_t opts = { .struct_size = sizeof(opts), .syntaxDictionary = path };
	FILE *fp;
	gs1_encoder *ctx;
	const char *uri;

	// Keys, qualifiers and convenience alphas that are not the first AI of their range
	fp = fopen(path, "wb");
	TEST_ASSERT(fp != NULL);
	if (!fp) return;
	fputs("01         *?  N14,csum,gcppos2  dlpkey       # GTIN\n", fp);
	fputs("15-17      *?  N6,yymmd0                      # DATE\n", fp);
	fputs("8017-8018   ?  N18,csum,gcppos2  dlpkey=8019  # GSRN\n", fp);
	fputs("8019        ?  N..10                          # SRIN\n", fp);
	fclose(fp);
	TEST_ASSERT((ctx = gs1_encoder_init_ex(NULL, &opts)) != NULL);
	remove(path);
	if (!ctx) return;
	ctx->permitConvenienceAlphas = true;			// No API so we hack this

	TEST_CHECK(gs1_encoder_setDataStr(ctx, "https://a/8018/123456789012345675/8019/123"));
	TEST_CHECK(strcmp(gs1_encoder_getAIdataStr(ctx), "(8018)123456789012345675(8019)123") == 0);
	TEST_CHECK(gs1_encoder_setDataStr(ctx, "https://a/gsrn/123456789012345675/srin/123"));
	TEST_CHECK(strcmp(gs1_encoder_getAIdataStr(ctx), "(8018)123456789012345675(8019)123") == 0);
	TEST_CHECK(gs1_encoder_setDataStr(ctx, "https://a/01/12312312312333?17=201225"));
	TEST_CHECK(strcmp(gs1_encoder_getAIdataStr(ctx), "(01)12312312312333(17)201225") == 0);
	TEST_CHECK(!gs1_encoder_setDataStr(ctx, "https://a/8018/123456789012345675?8019=123"));
	TEST_CHECK(ctx->err == gs1_encoder_eAI_SHOULD_BE_IN_PATH_INFO);
	TEST_CHECK(!gs1_encoder_setDataStr(ctx, "https://a/sscc/006141411234567890"));	// Alpha for an AI not in the dictionary
	TEST_CHECK(ctx->err == gs1_encoder_eNO_GS1_DL_KEYS_FOUND_IN_PATH_INFO);

	TEST_CHECK(gs1_encoder_setAIdataStr(ctx, "(8018)123456789012345675(8019)123"));
	TEST_CHECK((uri = gs1_encoder_getDLuri(ctx, "https://a")) != NULL && strcmp(uri, "https://a/8018/123456789012345675/8019/123") == 0);
	TEST_CHECK(gs1_encoder_setAIdataStr(ctx, "(01)12312312312333(16)201225"));
	TEST_CHECK((uri = gs1_encoder_getDLuri(ctx, "https://a")) != NULL && strcmp(uri, "https://a/01/12312312312333?16=201225") == 0);

	gs1_encoder_free(ctx);

}

#endif  /* EXCLUDE_SYNTAX_DICTIONARY_LOADER */


#endif  /* UNIT_TESTS */

