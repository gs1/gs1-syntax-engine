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

#ifndef AI_H
#define AI_H

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "syntax/gs1syntaxdictionary.h"

#define MAX_AIS			64
#define MIN_AI_LEN		2
#define MAX_AI_LEN		4
#define MAX_AI_VALUE_LEN	90
#define MAX_AI_ATTR_LEN		64
#define MAX_AI_TITLE_LEN	70


/*
 * If these are redefined then the macro expansions for the embedded AI table
 * will need to be changed.
 *
 * One more that last entry since we NULL terminate.
 *
 */
#define MAX_SPEC_COMPONENTS (5 + 1)		/* Currently AI (8001) = N4 N5 N3 N1 N1            */
#define MAX_LINTERS (3 + 1)		/* Currently AI (8014) = csumalpha,gcppos1,hasnondigit */


typedef enum {
	cset_none = 0,
	cset_X,					// CSET 82
	cset_N,					// Numeric
	cset_Y,					// CSET 39
	cset_Z,					// URI-safe base64
} cset_t;


// A single AI may consist of multiple concatenated components
struct aiComponent {
	cset_t cset;				// CSET table
	uint8_t min;				// Minimum length. Currently 0 for optional, 1 for mandatory
	uint8_t max;				// Maximum length
	bool opt;				// Optional final component
	gs1_linter_t linters[MAX_LINTERS];	// Linter functions applied to component
};


// Marks a char array that need not hold a NUL, e.g. one initialised from "3100" into char[4]
#if defined(__has_attribute)
#if __has_attribute(__nonstring__)
#define __ATTR_NONSTRING __attribute__ ((__nonstring__))
#endif
#endif
#ifndef __ATTR_NONSTRING
#define __ATTR_NONSTRING
#endif

struct aiEntry {
	char aiFirst[MAX_AI_LEN] __ATTR_NONSTRING;	// First AI of the range, as ailen digits without a NUL
	char aiLastDigit;			// Final digit of the range's last AI; a single AI is a range of one
	uint8_t ailen;				// Length of each AI of the range
	bool fnc1;				// FNC1 required as a separator
	uint8_t dlDataAttr;			// Permitted as a GS1 DL URI data attribute
	const struct aiComponent *spec;	// Format specification: components ending with cset_none; shared by AIs having the same spec
	const char *attrs;			// Key-value pair attributes, e.g. req, ex, etc.
	const char *title;			// Data title
};


typedef enum {
	aiValue_undef = 0,
	aiValue_aival,				// Extracted AI value pair
	aiValue_ccsep,				// Separator between linear and composite component AIs
	alValue_dlign,				// An ignored (non-numeric) query parameter of a DL URI (stored undecoded in aiValue.value)
} aiValueKind_t;

struct aiValue {
	const struct aiEntry *aiEntry;		// Entry in AI table; may be an "unknown" placeholder entry
	const char *ai;				// Start of the AI in the underlying buffer
	uint8_t ailen;				// Length of the AI
	const char *value;			// Start of the AI value in the underlying buffer
	uint16_t vallen;			// Length of the AI value; wider than ailen since DL "ignored" query params carry arbitrary-length non-AI data (fits in existing struct padding)
	aiValueKind_t kind;			// Kind of AI value
	uint8_t dlPathOrder;			// Denotes the position in a DL URI path component
};


// Features such as validation functions, some of which can be toggled
typedef bool (*gs1_encoder_validation_func_t)(gs1_encoder *ctx);

struct validationEntry {
	bool locked;				// Feature cannot be enabled/disabled via the API
	bool enabled;				// Feature is enabled
	gs1_encoder_validation_func_t fn;	// Optional validation function for the feature
};


/*
 * Syntactic sugar for initialising an aiEntry
 *
 */
#define DO_FNC1 true
#define NO_FNC1 false

#define NO_DATA_ATTR 0
#define DL_DATA_ATTR 1
#define XX_DATA_ATTR 2		// For unknown AIs, depends on gs1_encoder_vUNKNOWN_AI_DL_ATTR

#define MAN false
#define OPT true


#define COMP(c, mn, mx, o, l0, l1, l2) \
	{ .cset = cset_##c, .min = mn, .max = mx, .opt = o, .linters = { gs1_lint_##l0, gs1_lint_##l1, gs1_lint_##l2, NULL } }
#define SPEC_END { .cset = cset_none }
#define AI_ENTRY(a, z, f, d, s, k, t) {				\
		.aiFirst = a,					\
		.aiLastDigit = z,				\
		.ailen = (uint8_t)(sizeof(a) - 1),		\
		.fnc1 = f,					\
		.dlDataAttr = d,				\
		.spec = s,					\
		.attrs = k,					\
		.title = t,					\
	}
#define AI_ENTRY_TERMINATOR AI_ENTRY( "", '\0', 0, 0, NULL, "", "" )
#define cset_0 0
#define gs1_lint__ NULL

#ifdef UNIT_TESTS
// Entry with an inline format specification, e.g. N,6,6,MAN,yymmd0,_,_ for each component
#define AI_ENTRY_SPEC_VA(a, z, f, d, c1,mn1,mx1,o1,l00,l01,l02, c2,mn2,mx2,o2,l10,l11,l12, c3,mn3,mx3,o3,l20,l21,l22, c4,mn4,mx4,o4,l30,l31,l32, c5,mn5,mx5,o5,l40,l41,l42, k, t)	\
	AI_ENTRY(a, z, f, d, ((const struct aiComponent[]){							\
		COMP(c1,mn1,mx1,o1,l00,l01,l02), COMP(c2,mn2,mx2,o2,l10,l11,l12),				\
		COMP(c3,mn3,mx3,o3,l20,l21,l22), COMP(c4,mn4,mx4,o4,l30,l31,l32),				\
		COMP(c5,mn5,mx5,o5,l40,l41,l42), SPEC_END }), k, t)
#define PASS_ON(...) __VA_ARGS__
#define AI_ENTRY_SPEC(...) PASS_ON(AI_ENTRY_SPEC_VA(__VA_ARGS__))
#define __ 0,0,0,0,_,_,_		/* Unused component placeholder instead of e.g. X,1,30,MAN,csum,gcppos1 */
#endif


// Write to unbracketed AI dataStr checking for overflow against the
// destination's remaining capacity (ctx and dataStrCap must be in scope)
#define writeDataStr(v, v_len, offset) do {				\
	if (*(offset) + v_len > dataStrCap) {				\
		SET_ERR_V(DATA_TOO_LONG, MAX_DATA);			\
		goto fail;						\
	}								\
	memcpy(dataStr + *(offset), v, v_len);				\
	*(offset) += v_len;						\
	dataStr[*(offset)] = '\0';					\
} while (0)


#include "gs1encoders.h"

bool gs1_setAItable(gs1_encoder *ctx, struct aiEntry *table);
void gs1_sortAIs(gs1_encoder* ctx);
const struct aiEntry* gs1_lookupAIentry(const gs1_encoder *ctx, const char *ai, size_t ailen);
bool gs1_aiPrefixHasDerivedLength(const char *ai);
bool gs1_existsInAIdata(const gs1_encoder *ctx, const char *ai, size_t ailen, const char *ignoreAI, const struct aiValue **matchedAI);
bool gs1_aiValLengthContentCheck(gs1_encoder *ctx, const char *ai, size_t ailen, const struct aiEntry *entry, const char *aiVal, size_t vallen);
bool gs1_appendAIvalue(gs1_encoder *ctx, aiValueKind_t kind, const struct aiEntry *entry, const char *ai, uint8_t ailen, const char *value, uint16_t vallen, uint8_t dlPathOrder);
bool gs1_parseAIdata(gs1_encoder *ctx, const char *aiData, size_t aiDataLen, char *dataStr, size_t dataStrCap);
bool gs1_processAIdata(gs1_encoder *ctx, const char *dataStr, bool extractAIs);
bool gs1_validateAIs(gs1_encoder* ctx);
void gs1_loadValidationTable(gs1_encoder* ctx);


#ifdef UNIT_TESTS

void test_ai_lookupAIentry(void);
void test_ai_rangedAIs(void);
void test_ai_sortAIs(void);
void test_ai_existsInAIdata(void);
void test_ai_unknownAIsOfUnknownLength(void);
void test_ai_checkAIlengthByPrefix(void);
void test_ai_AItableVsPrefixLength(void);
void test_ai_AItableVsIsFNC1required(void);
void test_ai_AItableVsLoaderCaps(void);
#if !defined(EXCLUDE_SYNTAX_DICTIONARY_LOADER) && !defined(EXCLUDE_EMBEDDED_AI_TABLE)
void test_ai_embeddedVsLoadedTable(void);
#endif
void test_ai_parseAIdata(void);
void test_ai_linters(void);
void test_ai_errMarkup(void);
void test_ai_processAIdata(void);
#ifndef EXCLUDE_SYNTAX_DICTIONARY_LOADER
void test_ai_predefinedLength(void);
#endif
void test_ai_validateAIs(void);
void test_ai_lint_csumalpha(void);

#endif


#endif  /* AI_H */
