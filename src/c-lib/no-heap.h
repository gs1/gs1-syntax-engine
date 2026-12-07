/*
 *  Heap management for a build that needs no heap: every allocation fails.
 *
 *  The caller must provide the context storage to gs1_encoder_init_ex() and
 *  use the embedded AI table, so build with EXCLUDE_SYNTAX_DICTIONARY_LOADER.
 */
#ifndef NO_HEAP_H
#define NO_HEAP_H

#include <stddef.h>

#define GS1_ENCODERS_CUSTOM_MALLOC(sz) ((void)(sz), NULL)
#define GS1_ENCODERS_CUSTOM_CALLOC(nm, sz) ((void)(nm), (void)(sz), NULL)
#define GS1_ENCODERS_CUSTOM_REALLOC(p, sz) ((void)(p), (void)(sz), NULL)
#define GS1_ENCODERS_CUSTOM_FREE(p) ((void)(p))

#endif  /* NO_HEAP_H */
