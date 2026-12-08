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
 *  Make MSVC debug CRT reports fatal and print them, since a dialog hangs unattended runs.
 *
 */
#if defined(_MSC_VER) && defined(_DEBUG)
#  include <crtdbg.h>
#  include <stdio.h>
#  include <stdlib.h>
// cppcheck-suppress constParameterCallback ; signature fixed by _CRT_REPORT_HOOK
static int gs1_test_crt_report(int type, char *msg, int *ret) {
	(void)ret;
	fputs(msg, stderr);
	if (type != _CRT_WARN)
		abort();
	return 1;
}
#  define TEST_INIT do {						\
	_CrtSetReportHook(gs1_test_crt_report);				\
	_set_abort_behavior(0, _CALL_REPORTFAULT);			\
} while (0)
#endif


/*
 *  Permit sprintf on MacOS clang.
 *  Don't perform code analysis of third-party code that is only used for testing.
 *
 */
#if defined(__clang__)
#elif defined(__GNUC__)
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wsuggest-attribute=pure"
#  pragma GCC diagnostic ignored "-Wsign-conversion"
#elif defined(_MSC_VER)
#  include <CodeAnalysis/warnings.h>
#  pragma warning(push)
#  pragma warning(disable: ALL_CODE_ANALYSIS_WARNINGS)
#endif
#include "acutest.h"
#if defined(__clang__)
#elif defined(__GNUC__)
#  pragma GCC diagnostic pop
#elif defined(_MSC_VER)
#  pragma warning(pop)
#endif

#include <stddef.h>

#include "enc-private.h"
#include "dl.h"
#include "scandata.h"
#include "syn.h"


TEST_LIST = {

    /*
     * gs1encoders.c
     *
     */
    { "api_getVersion", test_api_getVersion },
    { "api_strtok_r", test_api_strtok_r },
    { "api_formatErrMsg", test_api_formatErrMsg },
    { "api_insertionSort", test_api_insertionSort },
    { "api_instanceSize", test_api_instanceSize },
    { "api_init", test_api_init },
#ifndef EXCLUDE_EMBEDDED_AI_TABLE
    { "api_init_deprecatedFlags", test_api_init_deprecatedFlags },
#endif
    { "api_init_opts_layout", test_api_init_opts_layout },
    { "api_init_enum_values", test_api_init_enum_values },
    { "api_defaults", test_api_defaults },
    { "api_sym", test_api_sym },
    { "api_addCheckDigit", test_api_addCheckDigit },
    { "api_permitUnknownAIs", test_api_permitUnknownAIs },
    { "api_permitZeroSuppressedGTINinDLuris", test_api_permitZeroSuppressedGTINinDLuris },
    { "api_validateAIassociations", test_api_validateAIassociations },
    { "api_validations", test_api_validations },
    { "api_getters", test_api_getters },
    { "api_dataStr", test_api_dataStr },
    { "api_getAIdataStr", test_api_getAIdataStr },
    { "api_setAIdataStrConstInput", test_api_setAIdataStrConstInput },
    { "api_getScanData", test_api_getScanData },
    { "api_setScanData", test_api_setScanData },
    { "api_getHRI", test_api_getHRI },
    { "api_copyHRI", test_api_copyHRI },
    { "api_getDLignoredQueryParams", test_api_getDLignoredQueryParams },
    { "api_copyDLignoredQueryParams", test_api_copyDLignoredQueryParams },
    { "api_allocFailures", test_api_allocFailures },
#ifndef EXCLUDE_EMBEDDED_AI_TABLE
    { "api_initNoHeap", test_api_initNoHeap },
#endif
#ifndef EXCLUDE_SYNTAX_DICTIONARY_LOADER
    { "api_outStrWorstCase", test_api_outStrWorstCase },
#endif
#if !defined(EXCLUDE_SYNTAX_DICTIONARY_LOADER) && !defined(EXCLUDE_EMBEDDED_AI_TABLE)
    { "api_brokenPrefixSyndict", test_api_brokenPrefixSyndict },
    { "api_tooManyDLkeyQualifiersSyndict", test_api_tooManyDLkeyQualifiersSyndict },
#endif


    /*
     * syn.c
     *
     */
#ifndef EXCLUDE_SYNTAX_DICTIONARY_LOADER
    { "syn_parseSyntaxDictionaryEntry", test_syn_parseSyntaxDictionaryEntry },
    { "syn_attrTemplateForm", test_syn_attrTemplateForm },
    { "syn_allocFailures", test_syn_allocFailures },
    { "syn_loadGrowth", test_syn_loadGrowth },
    { "syn_sharedSpecs", test_syn_sharedSpecs },
    { "syn_cannotReadFile", test_syn_cannotReadFile },
    { "syn_strdupFailures", test_syn_strdupFailures },
    { "syn_lineTooLong", test_syn_lineTooLong },
    { "syn_nulLeadingLine", test_syn_nulLeadingLine },
    { "syn_dictionaryOrder", test_syn_dictionaryOrder },
#endif


    /*
     * ai.c
     *
     */
    { "ai_lookupAIentry", test_ai_lookupAIentry },
    { "ai_rangedAIs", test_ai_rangedAIs },
    { "ai_sortAIs", test_ai_sortAIs },
    { "ai_existsInAIdata", test_ai_existsInAIdata },
    { "ai_unknownAIsOfUnknownLength", test_ai_unknownAIsOfUnknownLength },
    { "ai_test_ai_checkAIlengthByPrefix", test_ai_checkAIlengthByPrefix },
    { "ai_AItableVsPrefixLength", test_ai_AItableVsPrefixLength },
    { "ai_AItableVsIsFNC1required", test_ai_AItableVsIsFNC1required },
    { "ai_AItableVsLoaderCaps", test_ai_AItableVsLoaderCaps },
#if !defined(EXCLUDE_SYNTAX_DICTIONARY_LOADER) && !defined(EXCLUDE_EMBEDDED_AI_TABLE)
    { "ai_embeddedVsLoadedTable", test_ai_embeddedVsLoadedTable },
#endif
    { "ai_gs1_parseAIdata", test_ai_parseAIdata },
    { "ai_linters", test_ai_linters },
    { "ai_errMarkup", test_ai_errMarkup },
    { "ai_gs1_processAIdata", test_ai_processAIdata },
#ifndef EXCLUDE_SYNTAX_DICTIONARY_LOADER
    { "ai_predefinedLength", test_ai_predefinedLength },
#endif
    { "ai_validateAIs", test_ai_validateAIs },


    /*
     * dl.c
     *
     */
    { "dl_testValidateDLpathAIseq", test_dl_testValidateDLpathAIseq },
    { "dl_gs1_parseDLuri", test_dl_parseDLuri },
    { "dl_URIunescape", test_dl_URIunescape },
    { "dl_URIescape", test_dl_URIescape },
    { "dl_generateDLuri", test_dl_generateDLuri },
#ifndef EXCLUDE_SYNTAX_DICTIONARY_LOADER
    { "dl_allocFailures", test_dl_allocFailures },
#ifndef EXCLUDE_EMBEDDED_AI_TABLE
    { "dl_embeddedKeyQualifiers", test_dl_embeddedKeyQualifiers },
#endif
    { "dl_keyQualifierLimit", test_dl_keyQualifierLimit },
    { "dl_rangedAIs", test_dl_rangedAIs },
#endif


    /*
     * scandata.c
     *
     */
    { "scandata_validateParity", test_scandata_validateParity },
    { "scandata_generateScanData", test_scandata_generateScanData },
    { "scandata_processScanData", test_scandata_processScanData },

    { NULL, NULL }
};
