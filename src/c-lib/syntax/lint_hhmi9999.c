/*
 * GS1 Barcode Syntax Dictionary. Copyright (c) 2022-2026 GS1 AISBL.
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

/**
 * @file lint_hhmi9999.c
 *
 * @brief The `hhmi9999` linter ensures that the given data is meaningful time
 * as hours and minutes, in HHMI format, or the value "9999" which denotes that
 * no time is specified.
 *
 */


#include <assert.h>

#include "gs1syntaxdictionary.h"
#include "gs1syntaxdictionary-utils.h"


/**
 * Used to ensure that an AI component conforms to HHMI format or is the
 * string "9999".
 *
 * @param [in] data Pointer to the data to be linted. Must not be `NULL`.
 * @param [in] data_len Length of the data to be linted.
 * @param [out] err_pos To facilitate error highlighting, the start position of
 *                      the bad data is written to this pointer, if not `NULL`.
 * @param [out] err_len The length of the bad data is written to this pointer, if
 *                      not `NULL`.
 *
 * @return #GS1_LINTER_OK if okay.
 * @return #GS1_LINTER_HOUR_WITH_MINUTE_TOO_SHORT if the data is too short for HHMI format.
 * @return #GS1_LINTER_HOUR_WITH_MINUTE_TOO_LONG if the data is too long for HHMI format.
 * @return #GS1_LINTER_NON_DIGIT_CHARACTER if the data contains a non-digit character.
 * @return #GS1_LINTER_ILLEGAL_HOUR if the data contains an invalid hour.
 * @return #GS1_LINTER_ILLEGAL_MINUTE if the data contains an invalid minute.
 *
 * @note The hour and minute must both be filled with nines to denote that no
 *       time is specified. A partially filled value, such as "9930" or "1299",
 *       is not a valid time.
 *
 */
GS1_SYNTAX_DICTIONARY_API gs1_lint_err_t gs1_lint_hhmi9999(const char* const data, size_t data_len, size_t* const err_pos, size_t* const err_len)
{

	gs1_lint_err_t ret;

	assert(data);

	/*
	 * The data may contain the string "9999".
	 *
	 */
	if (data_len == 4 && data[0] == '9' && data[1] == '9' && data[2] == '9' && data[3] == '9')
		GS1_LINTER_RETURN_OK;

	/*
	 * Validate the data with the hhmi linter.
	 *
	 */
	ret = gs1_lint_hhmi(data, data_len, err_pos, err_len);

	assert(ret == GS1_LINTER_OK ||
	       ret == GS1_LINTER_HOUR_WITH_MINUTE_TOO_SHORT ||
	       ret == GS1_LINTER_HOUR_WITH_MINUTE_TOO_LONG ||
	       ret == GS1_LINTER_NON_DIGIT_CHARACTER ||
	       ret == GS1_LINTER_ILLEGAL_HOUR ||
	       ret == GS1_LINTER_ILLEGAL_MINUTE);

	if (GS1_LINTER_UNLIKELY(ret != GS1_LINTER_OK))
		GS1_LINTER_RETURN_ERROR(
			ret,
			*err_pos,
			*err_len
		);

	GS1_LINTER_RETURN_OK;

}


#ifdef UNIT_TESTS

#include "unittest.h"

void test_lint_hhmi9999(void)
{

	UNIT_TEST_PASS(gs1_lint_hhmi9999, "9999");

	UNIT_TEST_PASS(gs1_lint_hhmi9999, "0000");
	UNIT_TEST_PASS(gs1_lint_hhmi9999, "0959");
	UNIT_TEST_PASS(gs1_lint_hhmi9999, "1430");
	UNIT_TEST_PASS(gs1_lint_hhmi9999, "1909");
	UNIT_TEST_PASS(gs1_lint_hhmi9999, "2359");

	UNIT_TEST_FAIL(gs1_lint_hhmi9999, "9998", GS1_LINTER_ILLEGAL_HOUR, "*99*98");
	UNIT_TEST_FAIL(gs1_lint_hhmi9999, "9990", GS1_LINTER_ILLEGAL_HOUR, "*99*90");
	UNIT_TEST_FAIL(gs1_lint_hhmi9999, "9930", GS1_LINTER_ILLEGAL_HOUR, "*99*30");
	UNIT_TEST_FAIL(gs1_lint_hhmi9999, "9099", GS1_LINTER_ILLEGAL_HOUR, "*90*99");
	UNIT_TEST_FAIL(gs1_lint_hhmi9999, "2400", GS1_LINTER_ILLEGAL_HOUR, "*24*00");
	UNIT_TEST_FAIL(gs1_lint_hhmi9999, "1299", GS1_LINTER_ILLEGAL_MINUTE, "12*99*");
	UNIT_TEST_FAIL(gs1_lint_hhmi9999, "0999", GS1_LINTER_ILLEGAL_MINUTE, "09*99*");
	UNIT_TEST_FAIL(gs1_lint_hhmi9999, "2360", GS1_LINTER_ILLEGAL_MINUTE, "23*60*");

	UNIT_TEST_FAIL(gs1_lint_hhmi9999, "x999", GS1_LINTER_NON_DIGIT_CHARACTER, "*x*999");
	UNIT_TEST_FAIL(gs1_lint_hhmi9999, "9x99", GS1_LINTER_NON_DIGIT_CHARACTER, "9*x*99");
	UNIT_TEST_FAIL(gs1_lint_hhmi9999, "12x9", GS1_LINTER_NON_DIGIT_CHARACTER, "12*x*9");
	UNIT_TEST_FAIL(gs1_lint_hhmi9999, "129x", GS1_LINTER_NON_DIGIT_CHARACTER, "129*x*");
	UNIT_TEST_FAIL(gs1_lint_hhmi9999, "99x9", GS1_LINTER_ILLEGAL_HOUR, "*99*x9");		/* Hour is validated first */
	UNIT_TEST_FAIL(gs1_lint_hhmi9999, "999x", GS1_LINTER_ILLEGAL_HOUR, "*99*9x");

	UNIT_TEST_FAIL(gs1_lint_hhmi9999, "",      GS1_LINTER_HOUR_WITH_MINUTE_TOO_SHORT, "**");
	UNIT_TEST_FAIL(gs1_lint_hhmi9999, "9",     GS1_LINTER_HOUR_WITH_MINUTE_TOO_SHORT, "*9*");
	UNIT_TEST_FAIL(gs1_lint_hhmi9999, "99",    GS1_LINTER_HOUR_WITH_MINUTE_TOO_SHORT, "*99*");
	UNIT_TEST_FAIL(gs1_lint_hhmi9999, "999",   GS1_LINTER_HOUR_WITH_MINUTE_TOO_SHORT, "*999*");
	UNIT_TEST_FAIL(gs1_lint_hhmi9999, "99999", GS1_LINTER_HOUR_WITH_MINUTE_TOO_LONG, "*99999*");
	UNIT_TEST_FAIL(gs1_lint_hhmi9999, "12345", GS1_LINTER_HOUR_WITH_MINUTE_TOO_LONG, "*12345*");

}

#endif  /* UNIT_TESTS */
