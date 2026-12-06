/*
 * GS1 Barcode Syntax Dictionary. Copyright (c) 2023-2026 GS1 AISBL.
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
 * @file lint_cset64.c
 *
 * @brief The `cset64` linter ensures that the given data contains only
 * characters within the GS1 AI encodable character set 64 ("CSET 64").
 *
 * @remark CSET 64 is defined in the [GS1 General
 * Specifications](https://www.gs1.org/genspecs) table "GS1 AI encodable
 * character set 64 (file-safe / URI-safe base64)".
 *
 */

#include <assert.h>
#include <stddef.h>
#include <stdint.h>

#include "gs1syntaxdictionary.h"
#include "gs1syntaxdictionary-utils.h"


/**
 * Used to validate that an AI component conforms to `Z..99` syntax, and has
 * valid padding if provided.
 *
 * The data is base64url, as specified by RFC 4648 section 5, whose padding is
 * optional. When present, the padding completes the final group of four
 * characters, so the padded data is a multiple of four characters long, with
 * at most two pad characters. Unpadded data cannot have a final group of one
 * character, since no encoding produces one.
 *
 * The encoding must also be canonical, as defined by RFC 4648 section 3.5: in
 * a final group of two or three characters, the bits of the last character
 * that extend beyond the final octet must be zero.
 *
 * Note: The length of the component is validated by the framework that calls
 * this function.
 *
 * @param [in] data Pointer to the data to be linted. Must not be `NULL`.
 * @param [in] data_len Length of the data to be linted.
 * @param [out] err_pos To facilitate error highlighting, the start position of
 *                      the bad data is written to this pointer, if not `NULL`.
 * @param [out] err_len The length of the bad data is written to this pointer, if
 *                      not `NULL`.
 *
 * @return #GS1_LINTER_OK if okay.
 * @return #GS1_LINTER_INVALID_CSET64_PADDING if the data has an incorrect
 *         number of pad characters.
 * @return #GS1_LINTER_INVALID_CSET64_CHARACTER if the data contains a
 *         non-CSET 64 character.
 * @return #GS1_LINTER_INVALID_CSET64_LENGTH if the data has a length that no
 *         encoding produces.
 * @return #GS1_LINTER_INVALID_CSET64_ENCODING if the final character has
 *         non-zero unused bits, so is not that of a canonical encoding.
 *
 */
GS1_SYNTAX_DICTIONARY_API gs1_lint_err_t gs1_lint_cset64(const char* const data, size_t data_len, size_t* const err_pos, size_t* const err_len)
{

	/*
	 * CSET 64 characters: ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_
	 *
	 */
	static const uint64_t cset64_bitfield[] = {
		0x000000000004ffc0,		// 0-9, "-"
		0x7fffffe17fffffe0,		// A-Z, "_", a-z
		0x0000000000000000,
		0x0000000000000000
	};

	size_t pads, len, pos;
	unsigned char c;
	unsigned int value;

	assert(data);


	/*
	 * Count padding characters from the end
	 *
	 */
	for (pads = 0; pads < data_len && data[data_len - pads - 1] == '='; pads++);
	len = data_len - pads;

	if (GS1_LINTER_UNLIKELY(pads > 2 || (pads > 0 && data_len % 4 != 0)))
		GS1_LINTER_RETURN_ERROR(
			GS1_LINTER_INVALID_CSET64_PADDING,
			len,
			pads
		);

	/*
	 * Validate character set using bitfield lookup
	 *
	 */
	for (pos = 0; pos < len; pos++) {
		int valid;
		GS1_LINTER_BITFIELD_LOOKUP((unsigned char)data[pos], cset64_bitfield, valid);
		if (GS1_LINTER_UNLIKELY(!valid))
			GS1_LINTER_RETURN_ERROR(
				GS1_LINTER_INVALID_CSET64_CHARACTER,
				pos,
				1
			);
	}

	/*
	 * A final group of one character carries too few bits for an octet.
	 * Padded data cannot have one, having passed the padding check.
	 *
	 */
	if (GS1_LINTER_UNLIKELY(len % 4 == 1))
		GS1_LINTER_RETURN_ERROR(
			GS1_LINTER_INVALID_CSET64_LENGTH,
			len - 1,
			1
		);

	/*
	 * Only a final group of two or three characters has unused bits
	 *
	 */
	if (len % 4 == 0)
		GS1_LINTER_RETURN_OK;

	/*
	 * The last character of a final group of two characters carries four
	 * bits beyond the final octet, and that of a group of three carries two.
	 * A canonical encoding sets these unused bits to zero.
	 *
	 */
	c = (unsigned char)data[len - 1];
	if (c >= 'a')
		value = (unsigned int)(c - 'a' + 26);
	else if (c == '_')
		value = 63;
	else if (c >= 'A')
		value = (unsigned int)(c - 'A');
	else if (c >= '0')
		value = (unsigned int)(c - '0' + 52);
	else
		value = 62;	/* "-" */

	if (GS1_LINTER_UNLIKELY(value & (len % 4 == 2 ? 0x0fU : 0x03U)))
		GS1_LINTER_RETURN_ERROR(
			GS1_LINTER_INVALID_CSET64_ENCODING,
			len - 1,
			1
		);

	GS1_LINTER_RETURN_OK;

}


#ifdef UNIT_TESTS

#include "unittest.h"

void test_lint_cset64(void)
{

	UNIT_TEST_PASS(gs1_lint_cset64, "");

	// Padding is optional, but no encoding has a final group of one character
	UNIT_TEST_FAIL(gs1_lint_cset64, "1", GS1_LINTER_INVALID_CSET64_LENGTH, "*1*");
	UNIT_TEST_PASS(gs1_lint_cset64, "1w");
	UNIT_TEST_FAIL(gs1_lint_cset64, "12345", GS1_LINTER_INVALID_CSET64_LENGTH, "1234*5*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "1 345", GS1_LINTER_INVALID_CSET64_CHARACTER, "1* *345");

	// Padding, when present, completes a final group of four characters
	UNIT_TEST_PASS(gs1_lint_cset64, "12w");
	UNIT_TEST_PASS(gs1_lint_cset64, "12w=");
	UNIT_TEST_PASS(gs1_lint_cset64, "1w==");
	UNIT_TEST_FAIL(gs1_lint_cset64, "12=", GS1_LINTER_INVALID_CSET64_PADDING, "12*=*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "1==", GS1_LINTER_INVALID_CSET64_PADDING, "1*==*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "===", GS1_LINTER_INVALID_CSET64_PADDING, "*===*");

	UNIT_TEST_FAIL(gs1_lint_cset64, "1===", GS1_LINTER_INVALID_CSET64_PADDING, "1*===*");

	UNIT_TEST_FAIL(gs1_lint_cset64, "1234=", GS1_LINTER_INVALID_CSET64_PADDING, "1234*=*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "123==", GS1_LINTER_INVALID_CSET64_PADDING, "123*==*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "12===", GS1_LINTER_INVALID_CSET64_PADDING, "12*===*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "12====", GS1_LINTER_INVALID_CSET64_PADDING, "12*====*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "12=====", GS1_LINTER_INVALID_CSET64_PADDING, "12*=====*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "12======", GS1_LINTER_INVALID_CSET64_PADDING, "12*======*");

	UNIT_TEST_FAIL(gs1_lint_cset64, "=23", GS1_LINTER_INVALID_CSET64_CHARACTER, "*=*23");
	UNIT_TEST_FAIL(gs1_lint_cset64, "1=3", GS1_LINTER_INVALID_CSET64_CHARACTER, "1*=*3");
	UNIT_TEST_FAIL(gs1_lint_cset64, "=234", GS1_LINTER_INVALID_CSET64_CHARACTER, "*=*234");
	UNIT_TEST_FAIL(gs1_lint_cset64, "1=34", GS1_LINTER_INVALID_CSET64_CHARACTER, "1*=*34");
	UNIT_TEST_FAIL(gs1_lint_cset64, "12=4", GS1_LINTER_INVALID_CSET64_CHARACTER, "12*=*4");

	// RFC 4648 section 10 test vectors, which are identical in base64url,
	// with and without their padding
	UNIT_TEST_PASS(gs1_lint_cset64, "Zg==");		// "f"
	UNIT_TEST_PASS(gs1_lint_cset64, "Zg");
	UNIT_TEST_PASS(gs1_lint_cset64, "Zm8=");		// "fo"
	UNIT_TEST_PASS(gs1_lint_cset64, "Zm8");
	UNIT_TEST_PASS(gs1_lint_cset64, "Zm9v");		// "foo"
	UNIT_TEST_PASS(gs1_lint_cset64, "Zm9vYg==");		// "foob"
	UNIT_TEST_PASS(gs1_lint_cset64, "Zm9vYg");
	UNIT_TEST_PASS(gs1_lint_cset64, "Zm9vYmE=");		// "fooba"
	UNIT_TEST_PASS(gs1_lint_cset64, "Zm9vYmE");
	UNIT_TEST_PASS(gs1_lint_cset64, "Zm9vYmFy");		// "foobar"

	// RFC 3548 and other examples from the Go encoding/base64 tests,
	// converted to base64url, with and without their padding
	UNIT_TEST_PASS(gs1_lint_cset64, "FPucA9l-");		// 14 fb 9c 03 d9 7e
	UNIT_TEST_PASS(gs1_lint_cset64, "FPucA9k=");		// 14 fb 9c 03 d9
	UNIT_TEST_PASS(gs1_lint_cset64, "FPucA9k");
	UNIT_TEST_PASS(gs1_lint_cset64, "FPucAw==");		// 14 fb 9c 03
	UNIT_TEST_PASS(gs1_lint_cset64, "FPucAw");
	UNIT_TEST_PASS(gs1_lint_cset64, "c3VyZS4=");		// "sure."
	UNIT_TEST_PASS(gs1_lint_cset64, "c3VyZQ==");		// "sure"
	UNIT_TEST_PASS(gs1_lint_cset64, "c3Vy");		// "sur"
	UNIT_TEST_PASS(gs1_lint_cset64, "c3U=");		// "su"
	UNIT_TEST_PASS(gs1_lint_cset64, "bGVhc3VyZS4=");	// "leasure."
	UNIT_TEST_PASS(gs1_lint_cset64, "ZWFzdXJlLg==");	// "easure."
	UNIT_TEST_PASS(gs1_lint_cset64, "YXN1cmUu");		// "asure."
	UNIT_TEST_PASS(gs1_lint_cset64, "__8=");		// ff ff
	UNIT_TEST_PASS(gs1_lint_cset64, "AAAAAA");		// 00 00 00 00
	UNIT_TEST_PASS(gs1_lint_cset64, "AAAAAA==");
	UNIT_TEST_PASS(gs1_lint_cset64, "AAE=");		// 00 01
	UNIT_TEST_PASS(gs1_lint_cset64, "AAE");

	// The corrupt inputs from the Go encoding/base64 tests that concern
	// the character set or padding
	UNIT_TEST_FAIL(gs1_lint_cset64, "====", GS1_LINTER_INVALID_CSET64_PADDING, "*====*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "x===", GS1_LINTER_INVALID_CSET64_PADDING, "x*===*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "=AAA", GS1_LINTER_INVALID_CSET64_CHARACTER, "*=*AAA");
	UNIT_TEST_FAIL(gs1_lint_cset64, "A=AA", GS1_LINTER_INVALID_CSET64_CHARACTER, "A*=*AA");
	UNIT_TEST_FAIL(gs1_lint_cset64, "AA=A", GS1_LINTER_INVALID_CSET64_CHARACTER, "AA*=*A");
	UNIT_TEST_FAIL(gs1_lint_cset64, "AAAAA", GS1_LINTER_INVALID_CSET64_LENGTH, "AAAA*A*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "AA==A", GS1_LINTER_INVALID_CSET64_CHARACTER, "AA*=*=A");
	UNIT_TEST_FAIL(gs1_lint_cset64, "AAA=AAAA", GS1_LINTER_INVALID_CSET64_CHARACTER, "AAA*=*AAAA");
	UNIT_TEST_FAIL(gs1_lint_cset64, "A=", GS1_LINTER_INVALID_CSET64_PADDING, "A*=*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "A==", GS1_LINTER_INVALID_CSET64_PADDING, "A*==*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "AA=", GS1_LINTER_INVALID_CSET64_PADDING, "AA*=*");
	UNIT_TEST_PASS(gs1_lint_cset64, "AA==");
	UNIT_TEST_PASS(gs1_lint_cset64, "AAA=");
	UNIT_TEST_PASS(gs1_lint_cset64, "AAAA");
	UNIT_TEST_FAIL(gs1_lint_cset64, "AAAAAA=", GS1_LINTER_INVALID_CSET64_PADDING, "AAAAAA*=*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "YWJjZA=====", GS1_LINTER_INVALID_CSET64_PADDING, "YWJjZA*=====*");

	// In a final group of two characters, the last character has four unused
	// bits, and in a group of three it has two, which must all be zero
	UNIT_TEST_PASS(gs1_lint_cset64, "AA");
	UNIT_TEST_PASS(gs1_lint_cset64, "AQ");
	UNIT_TEST_PASS(gs1_lint_cset64, "Ag");
	UNIT_TEST_PASS(gs1_lint_cset64, "Aw");
	UNIT_TEST_FAIL(gs1_lint_cset64, "AB", GS1_LINTER_INVALID_CSET64_ENCODING, "A*B*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "AP", GS1_LINTER_INVALID_CSET64_ENCODING, "A*P*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "AR", GS1_LINTER_INVALID_CSET64_ENCODING, "A*R*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "Af", GS1_LINTER_INVALID_CSET64_ENCODING, "A*f*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "A-", GS1_LINTER_INVALID_CSET64_ENCODING, "A*-*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "A_", GS1_LINTER_INVALID_CSET64_ENCODING, "A*_*");
	UNIT_TEST_PASS(gs1_lint_cset64, "AAA");
	UNIT_TEST_PASS(gs1_lint_cset64, "AAE");
	UNIT_TEST_PASS(gs1_lint_cset64, "AAI");
	UNIT_TEST_PASS(gs1_lint_cset64, "AAM");
	UNIT_TEST_PASS(gs1_lint_cset64, "AAQ");
	UNIT_TEST_PASS(gs1_lint_cset64, "AAU");
	UNIT_TEST_PASS(gs1_lint_cset64, "AAY");
	UNIT_TEST_PASS(gs1_lint_cset64, "AAc");
	UNIT_TEST_PASS(gs1_lint_cset64, "AAg");
	UNIT_TEST_PASS(gs1_lint_cset64, "AAk");
	UNIT_TEST_PASS(gs1_lint_cset64, "AAo");
	UNIT_TEST_PASS(gs1_lint_cset64, "AAs");
	UNIT_TEST_PASS(gs1_lint_cset64, "AAw");
	UNIT_TEST_PASS(gs1_lint_cset64, "AA0");
	UNIT_TEST_PASS(gs1_lint_cset64, "AA4");
	UNIT_TEST_PASS(gs1_lint_cset64, "AA8");
	UNIT_TEST_FAIL(gs1_lint_cset64, "AAB", GS1_LINTER_INVALID_CSET64_ENCODING, "AA*B*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "AAD", GS1_LINTER_INVALID_CSET64_ENCODING, "AA*D*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "AAF", GS1_LINTER_INVALID_CSET64_ENCODING, "AA*F*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "AAz", GS1_LINTER_INVALID_CSET64_ENCODING, "AA*z*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "AA9", GS1_LINTER_INVALID_CSET64_ENCODING, "AA*9*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "AA-", GS1_LINTER_INVALID_CSET64_ENCODING, "AA*-*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "AA_", GS1_LINTER_INVALID_CSET64_ENCODING, "AA*_*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "12", GS1_LINTER_INVALID_CSET64_ENCODING, "1*2*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "12==", GS1_LINTER_INVALID_CSET64_ENCODING, "1*2*==");
	UNIT_TEST_FAIL(gs1_lint_cset64, "123", GS1_LINTER_INVALID_CSET64_ENCODING, "12*3*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "123=", GS1_LINTER_INVALID_CSET64_ENCODING, "12*3*=");
	UNIT_TEST_FAIL(gs1_lint_cset64, "Zh==", GS1_LINTER_INVALID_CSET64_ENCODING, "Z*h*==");	// Same octet as "Zg=="
	UNIT_TEST_FAIL(gs1_lint_cset64, "Zm9=", GS1_LINTER_INVALID_CSET64_ENCODING, "Zm*9*=");	// Same octets as "Zm8="
	UNIT_TEST_PASS(gs1_lint_cset64, "AAAAAw");
	UNIT_TEST_FAIL(gs1_lint_cset64, "AAAAAAx", GS1_LINTER_INVALID_CSET64_ENCODING, "AAAAAA*x*");

	// A 64-octet value, such as a digital signature, padded to 88 characters
	UNIT_TEST_PASS(gs1_lint_cset64, "AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8gISIjJCUmJygpKissLS4vMDEyMzQ1Njc4OTo7PD0-Pw==");
	UNIT_TEST_PASS(gs1_lint_cset64, "AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8gISIjJCUmJygpKissLS4vMDEyMzQ1Njc4OTo7PD0-Pw");

	UNIT_TEST_PASS(gs1_lint_cset64, "");
	UNIT_TEST_PASS(gs1_lint_cset64, "ABCDEFGHIJKLMNOPQRSTUVWXYZAA");
	UNIT_TEST_PASS(gs1_lint_cset64, "abcdefghijklmnopqrstuvwxyzAA");
	UNIT_TEST_PASS(gs1_lint_cset64, "0123456789-_");

	UNIT_TEST_FAIL(gs1_lint_cset64, "ABC ", GS1_LINTER_INVALID_CSET64_CHARACTER, "ABC* *");
	UNIT_TEST_FAIL(gs1_lint_cset64, "AB C", GS1_LINTER_INVALID_CSET64_CHARACTER, "AB* *C");
	UNIT_TEST_FAIL(gs1_lint_cset64, " ABC", GS1_LINTER_INVALID_CSET64_CHARACTER, "* *ABC");

	// Each character in turn, paired with a valid character where it is valid,
	// since a single character is not a possible encoding
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x01", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x01*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x02", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x02*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x03", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x03*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x04", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x04*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x05", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x05*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x06", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x06*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x07", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x07*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x08", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x08*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x09", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x09*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x0A", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x0A*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x0B", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x0B*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x0C", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x0C*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x0D", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x0D*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x0E", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x0E*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x0F", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x0F*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x10", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x10*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x11", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x11*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x12", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x12*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x13", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x13*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x14", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x14*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x15", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x15*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x16", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x16*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x17", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x17*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x18", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x18*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x19", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x19*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x1A", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x1A*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x1B", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x1B*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x1C", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x1C*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x1D", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x1D*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x1E", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x1E*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x1F", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x1F*");
	UNIT_TEST_FAIL(gs1_lint_cset64, " ",    GS1_LINTER_INVALID_CSET64_CHARACTER, "* *");
	UNIT_TEST_FAIL(gs1_lint_cset64, "!",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*!*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\"",   GS1_LINTER_INVALID_CSET64_CHARACTER, "*\"*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "#",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*#*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "$",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*$*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "%",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*%*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "&",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*&*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "'",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*'*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "(",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*(*");
	UNIT_TEST_FAIL(gs1_lint_cset64, ")",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*)*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "*",    GS1_LINTER_INVALID_CSET64_CHARACTER, "***");
	UNIT_TEST_FAIL(gs1_lint_cset64, "+",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*+*");
	UNIT_TEST_FAIL(gs1_lint_cset64, ",",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*,*");
	UNIT_TEST_PASS(gs1_lint_cset64, "-A");
	UNIT_TEST_FAIL(gs1_lint_cset64, ".",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*.*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "/",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*/*");
	UNIT_TEST_PASS(gs1_lint_cset64, "0A");
	UNIT_TEST_PASS(gs1_lint_cset64, "1A");
	UNIT_TEST_PASS(gs1_lint_cset64, "2A");
	UNIT_TEST_PASS(gs1_lint_cset64, "3A");
	UNIT_TEST_PASS(gs1_lint_cset64, "4A");
	UNIT_TEST_PASS(gs1_lint_cset64, "5A");
	UNIT_TEST_PASS(gs1_lint_cset64, "6A");
	UNIT_TEST_PASS(gs1_lint_cset64, "7A");
	UNIT_TEST_PASS(gs1_lint_cset64, "8A");
	UNIT_TEST_PASS(gs1_lint_cset64, "9A");
	UNIT_TEST_FAIL(gs1_lint_cset64, ":",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*:*");
	UNIT_TEST_FAIL(gs1_lint_cset64, ";",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*;*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "<",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*<*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "=",    GS1_LINTER_INVALID_CSET64_PADDING, "*=*");  // Bad padding
	UNIT_TEST_FAIL(gs1_lint_cset64, ">",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*>*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "?",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*?*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "@",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*@*");
	UNIT_TEST_PASS(gs1_lint_cset64, "AA");
	UNIT_TEST_PASS(gs1_lint_cset64, "BA");
	UNIT_TEST_PASS(gs1_lint_cset64, "CA");
	UNIT_TEST_PASS(gs1_lint_cset64, "DA");
	UNIT_TEST_PASS(gs1_lint_cset64, "EA");
	UNIT_TEST_PASS(gs1_lint_cset64, "FA");
	UNIT_TEST_PASS(gs1_lint_cset64, "GA");
	UNIT_TEST_PASS(gs1_lint_cset64, "HA");
	UNIT_TEST_PASS(gs1_lint_cset64, "IA");
	UNIT_TEST_PASS(gs1_lint_cset64, "JA");
	UNIT_TEST_PASS(gs1_lint_cset64, "KA");
	UNIT_TEST_PASS(gs1_lint_cset64, "LA");
	UNIT_TEST_PASS(gs1_lint_cset64, "MA");
	UNIT_TEST_PASS(gs1_lint_cset64, "NA");
	UNIT_TEST_PASS(gs1_lint_cset64, "OA");
	UNIT_TEST_PASS(gs1_lint_cset64, "PA");
	UNIT_TEST_PASS(gs1_lint_cset64, "QA");
	UNIT_TEST_PASS(gs1_lint_cset64, "RA");
	UNIT_TEST_PASS(gs1_lint_cset64, "SA");
	UNIT_TEST_PASS(gs1_lint_cset64, "TA");
	UNIT_TEST_PASS(gs1_lint_cset64, "UA");
	UNIT_TEST_PASS(gs1_lint_cset64, "VA");
	UNIT_TEST_PASS(gs1_lint_cset64, "WA");
	UNIT_TEST_PASS(gs1_lint_cset64, "XA");
	UNIT_TEST_PASS(gs1_lint_cset64, "YA");
	UNIT_TEST_PASS(gs1_lint_cset64, "ZA");
	UNIT_TEST_FAIL(gs1_lint_cset64, "[",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*[*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\\",   GS1_LINTER_INVALID_CSET64_CHARACTER, "*\\*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "]",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*]*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "^",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*^*");
	UNIT_TEST_PASS(gs1_lint_cset64, "_A");
	UNIT_TEST_FAIL(gs1_lint_cset64, "`",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*`*");
	UNIT_TEST_PASS(gs1_lint_cset64, "aA");
	UNIT_TEST_PASS(gs1_lint_cset64, "bA");
	UNIT_TEST_PASS(gs1_lint_cset64, "cA");
	UNIT_TEST_PASS(gs1_lint_cset64, "dA");
	UNIT_TEST_PASS(gs1_lint_cset64, "eA");
	UNIT_TEST_PASS(gs1_lint_cset64, "fA");
	UNIT_TEST_PASS(gs1_lint_cset64, "gA");
	UNIT_TEST_PASS(gs1_lint_cset64, "hA");
	UNIT_TEST_PASS(gs1_lint_cset64, "iA");
	UNIT_TEST_PASS(gs1_lint_cset64, "jA");
	UNIT_TEST_PASS(gs1_lint_cset64, "kA");
	UNIT_TEST_PASS(gs1_lint_cset64, "lA");
	UNIT_TEST_PASS(gs1_lint_cset64, "mA");
	UNIT_TEST_PASS(gs1_lint_cset64, "nA");
	UNIT_TEST_PASS(gs1_lint_cset64, "oA");
	UNIT_TEST_PASS(gs1_lint_cset64, "pA");
	UNIT_TEST_PASS(gs1_lint_cset64, "qA");
	UNIT_TEST_PASS(gs1_lint_cset64, "rA");
	UNIT_TEST_PASS(gs1_lint_cset64, "sA");
	UNIT_TEST_PASS(gs1_lint_cset64, "tA");
	UNIT_TEST_PASS(gs1_lint_cset64, "uA");
	UNIT_TEST_PASS(gs1_lint_cset64, "vA");
	UNIT_TEST_PASS(gs1_lint_cset64, "wA");
	UNIT_TEST_PASS(gs1_lint_cset64, "xA");
	UNIT_TEST_PASS(gs1_lint_cset64, "yA");
	UNIT_TEST_PASS(gs1_lint_cset64, "zA");
	UNIT_TEST_FAIL(gs1_lint_cset64, "{",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*{*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "|",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*|*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "}",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*}*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "~",    GS1_LINTER_INVALID_CSET64_CHARACTER, "*~*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x7F", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x7F*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x80", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x80*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x81", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x81*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x82", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x82*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x83", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x83*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x84", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x84*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x85", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x85*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x86", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x86*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x87", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x87*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x88", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x88*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x89", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x89*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x8A", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x8A*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x8B", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x8B*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x8C", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x8C*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x8D", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x8D*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x8E", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x8E*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x8F", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x8F*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x90", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x90*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x91", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x91*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x92", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x92*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x93", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x93*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x94", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x94*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x95", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x95*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x96", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x96*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x97", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x97*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x98", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x98*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x99", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x99*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x9A", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x9A*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x9B", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x9B*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x9C", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x9C*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x9D", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x9D*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x9E", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x9E*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\x9F", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\x9F*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xA0", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xA0*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xA1", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xA1*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xA2", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xA2*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xA3", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xA3*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xA4", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xA4*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xA5", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xA5*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xA6", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xA6*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xA7", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xA7*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xA8", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xA8*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xA9", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xA9*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xAA", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xAA*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xAB", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xAB*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xAC", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xAC*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xAD", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xAD*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xAE", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xAE*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xAF", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xAF*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xB0", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xB0*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xB1", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xB1*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xB2", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xB2*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xB3", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xB3*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xB4", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xB4*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xB5", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xB5*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xB6", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xB6*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xB7", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xB7*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xB8", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xB8*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xB9", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xB9*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xBA", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xBA*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xBB", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xBB*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xBC", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xBC*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xBD", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xBD*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xBE", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xBE*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xBF", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xBF*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xC0", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xC0*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xC1", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xC1*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xC2", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xC2*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xC3", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xC3*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xC4", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xC4*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xC5", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xC5*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xC6", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xC6*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xC7", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xC7*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xC8", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xC8*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xC9", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xC9*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xCA", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xCA*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xCB", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xCB*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xCC", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xCC*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xCD", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xCD*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xCE", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xCE*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xCF", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xCF*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xD0", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xD0*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xD1", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xD1*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xD2", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xD2*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xD3", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xD3*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xD4", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xD4*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xD5", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xD5*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xD6", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xD6*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xD7", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xD7*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xD8", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xD8*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xD9", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xD9*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xDA", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xDA*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xDB", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xDB*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xDC", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xDC*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xDD", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xDD*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xDE", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xDE*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xDF", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xDF*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xE0", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xE0*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xE1", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xE1*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xE2", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xE2*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xE3", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xE3*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xE4", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xE4*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xE5", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xE5*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xE6", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xE6*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xE7", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xE7*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xE8", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xE8*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xE9", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xE9*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xEA", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xEA*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xEB", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xEB*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xEC", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xEC*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xED", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xED*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xEE", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xEE*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xEF", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xEF*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xF0", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xF0*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xF1", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xF1*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xF2", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xF2*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xF3", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xF3*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xF4", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xF4*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xF5", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xF5*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xF6", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xF6*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xF7", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xF7*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xF8", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xF8*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xF9", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xF9*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xFA", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xFA*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xFB", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xFB*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xFC", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xFC*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xFD", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xFD*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xFE", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xFE*");
	UNIT_TEST_FAIL(gs1_lint_cset64, "\xFF", GS1_LINTER_INVALID_CSET64_CHARACTER, "*\xFF*");

}

#endif  /* UNIT_TESTS */
