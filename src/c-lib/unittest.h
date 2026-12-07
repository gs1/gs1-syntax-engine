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

#ifndef UNITTEST_H
#define UNITTEST_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gs1encoders.h"
#include "enc-private.h"


/*
 *  Convenience initialiser used by the test binaries. The AI-table source
 *  is selected by the GS1_TEST_SYNDICT env var: when set to a non-empty
 *  path the library loads that Syntax Dictionary file, aborting if it is not
 *  the table in use, rather than silently testing the embedded table again;
 *  when unset or empty the library uses the embedded table directly. CI
 *  exercises both paths by running the same test binary twice with and
 *  without the env var set.
 *
 */
static inline gs1_encoder *gs1_encoder_unit_test_init(void) {
	const char *syndict = getenv("GS1_TEST_SYNDICT");
	char msg[sizeof(((gs1_encoder*)NULL)->errMsg)] = "";
	gs1_encoder_init_opts_t opts = {
		.struct_size      = sizeof(gs1_encoder_init_opts_t),
		.flags            = gs1_encoder_iFALLBACK_ON_SYNDICT_ERROR,
		.syntaxDictionary = (syndict && *syndict) ? syndict : NULL,
		.msgBuf           = msg,
		.msgBufSize       = sizeof(msg),
	};
	gs1_encoder *ctx = gs1_encoder_init_ex(NULL, &opts);
#ifndef EXCLUDE_SYNTAX_DICTIONARY_LOADER
	if (ctx && opts.syntaxDictionary && !ctx->aiTableOwned) {
		fprintf(stderr, "GS1_TEST_SYNDICT=%s is not the AI table in use: %s\n", syndict, msg);
		abort();
	}
#endif
	return ctx;
}


/*
 *  For a test vector longer than MAX_DATA, as when the library is built with a
 *  small GS1_ENCODERS_MAX_DATA, check that the setter rejects it as too long,
 *  yielding true so that the vector's remaining checks are skipped
 *
 */
#define TEST_REJECTED_AS_TOO_LONG(setter, ctx, in)					\
	(strlen(in) > MAX_DATA &&							\
	 (TEST_CHECK(!(setter)((ctx), (in))),						\
	  TEST_CHECK((ctx)->err == gs1_encoder_eDATA_TOO_LONG),				\
	  true))


/* Expected-error alias: test call sites write OK for success */
#define gs1_encoder_eOK gs1_encoder_eNO_ERROR


#endif
