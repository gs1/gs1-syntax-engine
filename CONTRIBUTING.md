# GS1 Barcode Syntax Engine (Contributing)

This document is for developers contributing to the library, not users of the
library. It is authoritative for both human contributors and automated tools.

## Background

The GS1 Barcode Syntax Engine is a native C library with bindings for C#/.NET,
Java (JNI), Swift, and JavaScript/WebAssembly.

It is part of the [GS1 Barcode Syntax Resource](https://www.gs1.org/standards/gs1-barcodes/gs1-barcode-syntax-resource),
a suite of tools for implementing GS1 standards that also includes the
[GS1 Barcode Syntax Dictionary](https://github.com/gs1/gs1-syntax-dictionary).

It processes GS1 syntax data including:

- Application Identifier (AI) element strings (bracketed and unbracketed)
- GS1 Digital Link URIs
- Barcode scan data from various GS1 symbologies

The project is a reference implementation of a framework for processing the GS1
Barcode Syntax Dictionary and its associated Linters.

### Contribution Rules and Constraints

- Create atomic, logical commits that complete one task
- Match existing code style and idioms
- Ensure unit tests cover new functionality and error conditions
- Document code that works around compiler bugs or satiates static analysers with a comment explaining why
- Don't create breaking changes affecting the public API, i.e. don't force
  code changes upon users of the library or require re-linking. Use
  `GS1_ENCODERS_DEPRECATED` macro for functions being phased out
- Avoid deeply nested code by exiting blocks early with `return`, `continue`, `break`, etc.
- Regenerate documentation, including API references and examples, whenever there are changes.

### Generated and Vendored-in Files

These files are automatically generated or synced from external sources - do not edit directly:

| Path                    | Source                        | Regenerate with       |
|-------------------------|-------------------------------|-----------------------|
| `src/c-lib/syntax/*`    | GS1 Syntax Dictionary project | `make syncsyntaxdict` |
| `src/c-lib/aitable.inc` | gs1-syntax-dictionary.txt     | `make syncsyntaxdict` |

## LLM Rules

- Do not push commits or rewrite history
- If a file is updated then its copyright date should be bumped to the current year
- Backup work before running irreversible commands
- Plan complex tasks; interview the user regarding significant design choices
- Always search for and follow pre-existing patterns before writing code

## C Programming Goals

The C library is suitable for embedded, desktop, and server environments. Code
should be portable and avoid platform-specific dependencies.

As a reference implementation, the code should be efficient yet instructive.
Avoid opinionated abstractions that enforce a particular way of performing
standard GS1 processes - the library demonstrates how to process GS1 data, not
how users must structure their applications.

### Coding Standards

- C code must compile on MSVC, GCC and Clang (including Apple's Clang variant)
- All C code must compile cleanly with `-Wall -Wextra -Wconversion -Werror -pedantic`
- The library depends only on ISO C99, which the Makefile enforces with `-std=c99`; POSIX-only interfaces such as `strtok_r`, `strnlen`,
  `ssize_t` and `alloca` must not be used by the library sources
- Use `const` liberally - both for pointer targets and the pointers themselves: `const char* const str`
- Use Doxygen-style comments for public API functions (`@param`, `@return`, `@note`)
- Use `size_t` for iterating unbounded memory, otherwise native-width `int` if sufficient; avoid smaller types that may actually reduce performance
- Use `DIAG_{PUSH,POP,DISABLE_*}` macros to suppress warnings in specific code sections while maintaining `-Werror` builds
- Don't cast a pointer to a type of stricter alignment, e.g. a `char` buffer to a struct, since an unaligned access faults on cores such as the Cortex-M0+;
  the Makefile enforces this on every target with GCC's `-Wcast-align=strict` or Clang's `-Wcast-align`

### Error Handling

**Error state pattern:**

- Public API functions begin with `reset_error(ctx)` to clear previous error state
- Setter functions return `bool` (true=success, false=failure)
- Error details stored in context, retrieved via `gs1_encoder_getErrMsg(ctx)`
- Use `SET_ERR()` and `SET_ERR_V()` macros for consistent error reporting with optional format arguments
- The messages are formatted by `gs1_formatErrMsg()` rather than `snprintf()`, so they may use only the conversions
  `%s`, `%.<n>s`, `%.*s`, `%c`, `%d` and `%%`, which CI checks

**Appropriate use of goto is encouraged:**

- Jumping to a common cleanup/exit block (e.g., `goto fail`, `goto out`)
- Retry logic with backward jumps (e.g., `goto again`, `goto redo`)
- Skipping forward to avoid a long nested block

**Assertions for preconditions:**

- Use `assert()` for internal function contracts and invariants
- Document assumptions about parameters (e.g., valid pointers, length constraints)
- Assertions are for programmer errors, not user input validation
- Assertions are extremely valuable for fuzzing - they catch invariant violations that might otherwise cause silent corruption or go unnoticed
- Prefer `assert()` over `LCOV_EXCL_LINE` when a branch is unreachable by an
  invariant — the assert documents and enforces the invariant.
- Reserve `LCOV_EXCL_LINE` (with a one-line justification) for legitimate
  defensive code that is not invariant-violating: general-utility behaviour
  not exercised by current callers, error-classification arms only reachable
  under build-flag combinations, or test-helper cleanup that only fires on
  test failure.

### Memory Allocation

**Context buffers**: Most working buffers are pre-allocated within the context
struct, avoiding per-call heap allocation. Prefer using context buffers over
allocating new memory.

**Heap allocation**:

- Don't heap allocate after init is complete.
- Don't heap allocate at all when the caller provides the context storage and
  the embedded AI table is used; `test_api_initNoHeap` enforces this.
- Always use the allocation macros, never direct `malloc`/`calloc`/`realloc`/`free`:

| Macro                  | Wraps     |
|------------------------|-----------|
| `GS1_ENCODERS_MALLOC`  | `malloc`  |
| `GS1_ENCODERS_CALLOC`  | `calloc`  |
| `GS1_ENCODERS_REALLOC` | `realloc` |
| `GS1_ENCODERS_FREE`    | `free`    |

These macros are defined in `enc-private.h`. By default they call the
standard library functions. Users can override them at compile time by
defining `GS1_ENCODERS_CUSTOM_HEAP_MANAGEMENT_H` to a header file that
provides `GS1_ENCODERS_CUSTOM_MALLOC`, `GS1_ENCODERS_CUSTOM_CALLOC`,
`GS1_ENCODERS_CUSTOM_REALLOC`, and `GS1_ENCODERS_CUSTOM_FREE` macros. See
the [C API documentation](https://gs1.github.io/gs1-syntax-engine/) for a
custom heap management example.

**Stack allocation**:

- Use automatic arrays sized from the compile-time implementation limits, with
  an `assert()` tying the runtime length to the bound
- Don't use `alloca` or variable-length arrays: they defeat the static stack
  analysis that embedded integrators rely on, `alloca` has no failure mode, and
  neither is available on MSVC. The Makefile enforces this with `-Wvla -Walloca`
- Keep each function's stack frame within 2048 bytes, which the Makefile
  enforces with `-Wframe-larger-than` for builds without the unit tests or
  instrumentation. This is a ratchet against growth, so move large working
  storage into the context rather than raising the limit
- Don't recurse, so that the worst-case stack depth remains bounded

### Performance Patterns

The codebase prioritises performance and minimal allocations. Follow these
patterns:

**Avoid redundant work and temporary buffers:**

- Write directly to output rather than intermediate buffers
- For internal purposes, pass position and length rather than building C strings
- Use in-place tokenization (`gs1_tokenise` utility) to avoid allocations during parsing
- Track output position instead of using `strcat`/`strncat`
- Don't walk strings multiple times (e.g., `strspn` then `strlen`)
- Cache and pass string lengths instead of repeated `strlen` calls
- Hoist invariants like `strlen` out of loops
- Internal functions should accept pointer and length rather than NUL-terminated strings - the caller typically already knows the length

**Efficient lookups and avoiding expensive functions:**

- Use lookup tables for character validation instead of walking lists
- Use binary search for sorted data (see `gs1_bsearch` utility)
- Use bitfields to track sets efficiently (e.g., emitted AIs)
- Precompute repeatedly accessed data at compile time or load time (e.g., `ailen` field)
- No `sprintf`/`snprintf` - use `memcpy` with tracked output position
- No `strspn`/`strchr` for single characters - use direct comparisons
- Avoid `atof`/`strtoul` where a direct implementation is more efficient (for simple cases)
- Prefer `memcpy` over `strcpy`/`strncpy` when length is already known

**Compiler hints:**

- Mark functions as `pure` or `const` where applicable
- Use `likely`/`unlikely` to hint that error paths are unlikely

### Naming Conventions

Use prefixes to avoid collisions with user code:

| Scope                | Prefix          | Example                     |
|----------------------|-----------------|-----------------------------|
| Public API functions | `gs1_encoder_`  | `gs1_encoder_init_ex()`     |
| Public types         | `gs1_encoder_`  | `gs1_encoder_symbologies_t` |
| Public macros        | `GS1_ENCODERS_` | `GS1_ENCODERS_API`          |
| Internal functions   | `gs1_`          | `gs1_parseAIdata()`         |

## Directory Structure

### Source Code

| Directory            | Purpose                                                           |
|----------------------|-------------------------------------------------------------------|
| `src/c-lib/`         | Native C library, unit tests, fuzzers, console demo application   |
| `src/c-lib/syntax/`  | Linter routines (synced from gs1-syntax-dictionary project)       |
| `src/dotnet-lib/`    | C# .NET P/Invoke wrapper                                          |
| `src/dotnet-app/`    | Demo C# .NET desktop application (WPF)                            |
| `src/java/`          | Java JNI wrapper and demo console application                     |
| `src/swift/`         | Swift package with demo console application                       |
| `src/js-wasm/`       | JavaScript wrapper with demo web and Node.js applications         |
| `src/android/`       | Android Studio project for mobile integration demo                |
| `src/ios/`           | Xcode project for iOS integration demo                            |
| `src/contrib/`       | Community-contributed bindings (Rust, Python) - proof of concept  |

### Key C Library Files

| File                         | Purpose                                              |
|------------------------------|------------------------------------------------------|
| `gs1encoders.h`              | Public C API header with all exported functions      |
| `gs1encoders.hpp`            | Header-based C++ wrapper (requires C++17 or later)   |
| `enc-private.h`              | Private header with internal definitions             |
| `gs1encoders.c`              | API implementation and context management            |
| `ai.c`                       | Application Identifier processing and validation     |
| `dl.c`                       | GS1 Digital Link URI processing                      |
| `scandata.c`                 | Barcode scan data parsing for various symbologies    |
| `syn.c`                      | Syntax Dictionary file parsing                       |
| `gs1-syntax-dictionary.txt`  | Vendored copy of GS1 Barcode Syntax Dictionary       |
| `aitable.inc`                | Embedded AI table (generated from Syntax Dictionary) |
| `syntax/*`                   | Vendored copy of Syntax Dictionary linter routines   |
| `no-heap.h`                  | Heap stubs for a build that needs no allocator       |
| `debug.h`                    | Debugging macros (`DEBUG_PRINT`)                     |
| `tr.h`, `tr_EN.h`            | Error message translation system                     |
| `example.c`                  | C API usage example (`make example`)                 |
| `gs1encoders-cpp-app.cpp`    | C++ console demo application source (`make app-cpp`) |
| `gs1encoders-test.c`         | C unit test harness                                  |
| `gs1encoders-cpp-test.cpp`   | C++ wrapper unit test harness (`make test-cpp`)      |
| `gs1encoders-fuzzer-*.c`     | Fuzzer entry points (ais, data, dl, scandata, syn)   |
| `build-embedded-ai-table.pl` | Generates `aitable.inc` from Syntax Dictionary       |

## Documentation

### User Documentation

| Location                                        | Content                                                 |
|-------------------------------------------------|---------------------------------------------------------|
| <https://github.com/gs1/gs1-syntax-engine/wiki> | User guides for demo applications, deployment scenarios |
| <https://gs1.github.io/gs1-syntax-engine/>      | Hosted API reference (C, C#, Java, JavaScript, Swift)   |

Wiki pages to update when demo application behavior changes:

- Console Application User Guide
- Desktop Application User Guide
- Example Web Service And User Application

### API Reference

The `docs/` directory contains generated API documentation:

- **C**: Doxygen (HTML)
- **C#**: DocFX
- **Java**: Javadoc
- **JavaScript**: JSDoc
- **Swift**: DocC

Rebuild with `make docs`.

## Code Structure

### Library Instance Pattern

The library uses an opaque context pattern. All state is maintained in
`gs1_encoder` instances:

```c
gs1_encoder *ctx = gs1_encoder_init_ex(NULL, NULL);
// ... use ctx ...
gs1_encoder_free(ctx);
```

The library is thread-safe when each thread uses its own context instance. The
context contains all state and working memory for each instance of the library.

### Public vs Private Headers

| Header            | Purpose                                                |
|-------------------|--------------------------------------------------------|
| `gs1encoders.h`   | Public C API - included by user application code       |
| `gs1encoders.hpp` | Header-based C++ wrapper around `gs1encoders.h`        |
| `enc-private.h`   | Private internals - included only by this library      |

The public header declares `gs1_encoder` as an opaque incomplete type. The
private header contains the complete struct definition. This separation:

- Hides implementation details from library users
- Allows internal changes without breaking the public API
- Enforces that users access state only through API functions

### Symbol Visibility

The library is compiled with `-fvisibility=hidden` so all symbols are hidden by
default. Only public API functions are exported:

- Non-static, internal functions remain hidden from the shared library unless marked with `GS1_ENCODERS_API`
- Use `static` for file-local helper functions

### Functional API for Language Bindings

The C library provides a functional interface designed to be wrapped by
object-oriented bindings:

| C library Pattern                                      | Wrapper Pattern                               |
|--------------------------------------------------------|-----------------------------------------------|
| `gs1_encoder_init_ex()` returns opaque `ctx`           | Constructor stores `ctx` as private handle    |
| `gs1_encoder_free(ctx)`                                | Custom destructor, either GC or explicit call |
| `gs1_encoder_getX(ctx)` / `gs1_encoder_setX(ctx, val)` | Property or getter/setter methods             |
| `bool` return indicates success/failure                | Throw exception on failure                    |
| `gs1_encoder_getErrMsg(ctx)`                           | Exception message source                      |

The `ctx` pointer is a handle requiring cleanup via `gs1_encoder_free()`.
Languages handle this differently, based on development norms:

- **C#**: Destructor (`~GS1Encoder()`) calls free automatically via garbage collection
- **JavaScript**: Explicit `free()` method must be called by the user

All context initialisation occurs in `gs1_encoder_init_ex()`, and all working
buffers are contained within the context struct.

Wrappers access all state through accessor functions
(`gs1_encoder_getX`/`gs1_encoder_setX`), never directly accessing struct
fields. This avoids dependencies on the private struct layout and allows
internal changes without breaking wrappers.

Wrappers don't manage memory - they simply copy data from the context's
buffers.

This pattern enables idiomatic APIs in each target language while the C library
remains simple and portable.

### Extensible Options Pattern

The `gs1_encoder_init_ex()` function uses a versioned options struct to avoid
ABI ossification:

```c
struct gs1_encoder_init_opts {
    size_t struct_size;  // Must be sizeof(gs1_encoder_init_opts_t)
    // ... other fields ...
};
```

- Caller sets `struct_size = sizeof(gs1_encoder_init_opts_t)` at compile time
- New fields are always added at the end of the struct
- Library compares `opts->struct_size` to detect older callers and use defaults for new fields

This allows the options struct to grow over time without breaking existing
compiled code.

### Embedded AI Table

The embedded AI table (`aitable.inc`) uses a macro-based DSL for compile-time
initialization. Each distinct format specification ("spec") is defined once,
as a sequence of components named after it, and is shared by every AI having
that spec. Like the Syntax Dictionary, the table has one entry for each AI or
range of AIs, giving the first AI and the final digit of the last:

```c
static const struct aiComponent spec_N14_csum_gcppos2[] = { COMP( N,14,14,MAN,csum,gcppos2,_ ), SPEC_END };
...
AI_ENTRY( "01",   '1', NO_FNC1, DL_DATA_ATTR, spec_N14_csum_gcppos2, "ex=255,37 dlpkey=22,10,21|235", "GTIN" ),
...
AI_ENTRY( "3100", '5', NO_FNC1, DL_DATA_ATTR, spec_N6, "req=01,02 ex=310n", "NET WEIGHT (kg)" ),
```

Techniques used:

- **Token concatenation**: `cset_##c` and `gs1_lint_##l0` convert symbolic names (e.g., `N`, `csum`) into C identifiers (`cset_N`, `gs1_lint_csum`)
- **Shared specs and ranges**: about 70 distinct specs serve over 500 AIs in about 220 entries, so storing each once keeps the table small
- **Self-documenting constants and names**: `DO_FNC1`, `NO_FNC1`, `MAN`, `OPT` and the spec names make entries readable
- **Compile-time length**: `sizeof(ai) - 1` calculates AI string length without runtime cost
- **Static initialization**: The entire table is initialized at compile time with zero runtime parsing

This provides a human-readable format that is type-checked by the compiler and has no runtime overhead.

The generator also emits the sorted list of DL key-qualifier sequences derived
from the `dlpkey` attributes, which `gs1_populateDLkeyQualifiers` would
otherwise build on the heap at init. That function remains for tables loaded
from a Syntax Dictionary file, and `test_dl_embeddedKeyQualifiers` checks that
the two lists agree.

A table entry describes the syntax of each AI in its range, so code that needs
a particular AI takes it from the AI data rather than from the entry. A loaded
Syntax Dictionary stores a spec once for each run of consecutive entries
having it, which is cheaper to find than a spec shared by every entry, as in
the embedded table. The loader grows the entries and specs to fit the
dictionary, then resizes them into a single allocation.
`test_ai_embeddedVsLoadedTable` checks that the embedded table matches the
vendored Syntax Dictionary as loaded.

### Unknown AI Vivification

When `permitUnknownAIs` is enabled, `gs1_lookupAIentry` returns pseudo
`aiEntry` structs for AIs not present in the AI table rather than returning
`NULL`. The pseudo-entries are selected based on the AI length and value
length implied by the AI's prefix (e.g. `unknownAI4fixed6` for a 4-digit AI
whose prefix implies a 6-digit fixed-length value). These static entries
have empty attribute strings, so they pass through processing without
triggering linting or DL attribute checks, but they still participate in
mutual exclusivity validation via the `ex=` mechanism.

### Error Message Translations

Translations use conditional include files selected at compile time:

- Default language: `EN` (override with `-DGS1_ENCODERS_ERR_LANG=XX`)
- Macro expansion generates `#include "tr_EN.h"` (or other language file)
- `SET_ERR(x)` and `SET_ERR_V(x, ...)` macros look up translated strings via `ERR_TR(x)`

### Internal Helper Functions

Reusable utilities in `enc-private.h`:

| Function            | Purpose                                                     |
|---------------------|-------------------------------------------------------------|
| `gs1_binarySearch`  | Binary search with compare and optional validate callbacks  |
| `gs1_insertionSort` | Stable sort with the interface of `qsort`, for short arrays |
| `gs1_tokenise`      | In-place tokenization without allocation                    |
| `gs1_allDigits`     | Check if buffer contains only digits                        |

**Binary search with validation**: `gs1_binarySearch` takes two function pointers:

- `compare(key, element, index)`  - standard comparison for search
- `validate(key, element, index)` - optional post-match validation

Returns:

- `>= 0`                 - index, if found and valid
- `GS1_SEARCH_NOT_FOUND` - no match
- `GS1_SEARCH_INVALID`   - match found, but validation failed

This pattern enables prefix-based lookups with additional constraints. For
example, AI lookups find a prefix match, then validate that the AI length is
correct and doesn't conflict with known AIs. Multiple entries may compare
equal (e.g. AIs sharing a prefix like `333n`), so when validation fails on
the initial match the function scans adjacent entries with the same
comparison key before returning `GS1_SEARCH_INVALID`.

The distinct return values allow callers to differentiate "unknown AI" from
"invalid AI".

### Debugging

Use `DEBUG_PRINT()` macro for diagnostic output during development:

- Enabled by compiling with `DEBUG=yes` (e.g., `make DEBUG=yes`)
- Compiles to empty statement when disabled - no runtime overhead
- Useful for tracing AI parsing, DL URI processing, and validation flow

### Unit Test Pattern

Unit tests are embedded within the source files they test, not in separate test
files. This keeps tests close to the implementation and ensures they are
updated together.

Tests use the Acutest framework.

**Test function structure:**

- Test functions are defined in `.c` files, guarded by `#ifdef UNIT_TESTS`
- Declarations go in corresponding `.h` files, also guarded by `#ifdef UNIT_TESTS`
- Functions follow the naming convention `test_<module>_<description>(void)`

**General test patterns:**

```c
void test_ai_lookupAIentry(void) {
    gs1_encoder* ctx;
    TEST_ASSERT((ctx = gs1_encoder_unit_test_init()) != NULL);
    TEST_CHECK(strcmp(gs1_lookupAIentry(ctx, "01", 2)->ai, "01") == 0);
    gs1_encoder_free(ctx);
}
```

`gs1_encoder_unit_test_init()` (from `unittest.h`) wraps `gs1_encoder_init_ex()`
with `iFALLBACK_ON_SYNDICT_ERROR` and reads the Syntax Dictionary path from the
`GS1_TEST_SYNDICT` env var, so CI exercises both the Syntax-Dictionary load
path and the embedded-table fallback by running the same binary twice with
and without the env var set.

## Build

### C Library (Linux/macOS)

```bash
cd src/c-lib

# Build library and standalone static C++ console app (default)
make -j $(nproc)

# Build all targets (libraries, C++ console apps and C example)
make -j $(nproc) all

# Build specific targets
make -j $(nproc) lib         # Both shared and static libraries
make -j $(nproc) libshared   # Shared library only
make -j $(nproc) libstatic   # Static library only
make -j $(nproc) example         # C API example using shared library
make -j $(nproc) app-cpp         # C++ console app using shared library
make -j $(nproc) app-cpp-static  # Standalone static C++ console app

# Pass compile-time configuration macros
make -j $(nproc) lib EXTRA_CFLAGS=-DEXCLUDE_SYNTAX_DICTIONARY_LOADER
make -j $(nproc) test EXTRA_CFLAGS=-DGS1_ENCODERS_MAX_DATA=512
```

Note: On macOS use `sysctl -n hw.ncpu` instead of `$(nproc)`.

### C Library (Windows)

```bash
msbuild /p:Configuration=release /p:Platform="x86" /warnaserror src\gs1encoders.sln
```

### WebAssembly

```bash
# Using Emscripten Docker container
docker run --rm -v $(pwd):/src -u $(id -u):$(id -g) emscripten/emsdk make -C src/c-lib wasm

# Directly
make -C src/c-lib wasm

# Pure JavaScript (asm.js) alternative
make -C src/c-lib wasm JSONLY=yes
```

### Java

```bash
make -C src/c-lib -j $(nproc) libstatic
ant -f src/java/build.xml test
```

### npm Package (for releases)

```bash
cd src/js-wasm
npm install
npm test
npm pack
```

### iOS App

The iOS demo is a SwiftUI application that uses the Swift package from `src/swift/` and Google ML Kit for barcode scanning.

```bash
cd src/ios
pod install
xcodebuild -workspace "GS1 Encoders App.xcworkspace" -scheme "GS1 Encoders App" build \
    CODE_SIGN_IDENTITY="" CODE_SIGNING_REQUIRED=NO
```

### Android App

The Android demo is a Kotlin application that integrates the C library via NDK/CMake and uses Google ML Kit with CameraX for barcode scanning.

```bash
cd src/android
./gradlew build --no-daemon
```

## Testing

### Unit Tests

```bash
cd src/c-lib

# Build and run all tests
make -j $(nproc) test

# Build and run with LLVM sanitizers (recommended)
make -j $(nproc) test SANITIZE=yes

# Build and run including slow tests
make -j $(nproc) test SLOW_TESTS=yes

# Build and run the tests whose names contain a word, e.g. ai_lookupAIentry
make test TEST=ai

# Run tests against an external Syntax Dictionary
GS1_TEST_SYNDICT=$(pwd)/gs1-syntax-dictionary.txt make test

# Run tests against the embedded AI table only (env var unset or empty)
make test

# Build and run the C++17 wrapper test binary
make -j $(nproc) test-cpp

# MemorySanitizer (detects reads of uninitialised memory; requires clang)
make -j $(nproc) test MSAN=yes

# GCC static analyser
make -j $(nproc) test ANALYZER=yes

# Cross-build for a Cortex-M core and run under QEMU with semihosting
# (requires gcc-arm-none-eabi, libnewlib-arm-none-eabi and qemu-system-arm)
make -j $(nproc) test-cortex-m
make -j $(nproc) test-cortex-m CORTEX_M_CPU="-mcpu=cortex-m7" CORTEX_M_MACHINE=mps2-an500

# Code coverage report (generates build-coverage/coverage-report/)
# CI enforces 100% line coverage via `lcov --fail-under-lines 100`
make coverage
```

**Malloc fault injection**: Unit tests exercise every allocation failure path
using a countdown-based injection framework (`test-heap.h`). The test build
uses `-DGS1_ENCODERS_CUSTOM_HEAP_MANAGEMENT_H=test-heap.h` to redirect the
`GS1_ENCODERS_*` allocation macros through a wrapper that returns `NULL`
when a shared counter (`test_alloc_fail_at`) reaches zero. Tests iterate
over all allocation sites to verify graceful failure handling.

### Fuzzing

Coverage-guided fuzzing is provided by LLVM's LibFuzzer. Five fuzzers target
different entry points: `ais`, `data`, `dl`, `scandata`, and `syn`.

```bash
cd src/c-lib

# Build all fuzzers
make -j $(nproc) fuzzer

# Build a specific fuzzer
make -j $(nproc) fuzzer-ais
```

The build automatically seeds empty corpus directories by extracting quoted
strings from test source files and merging them via LibFuzzer's `-merge=1`
mode. This provides meaningful starting inputs derived from unit tests. Each
seed is first run through its target, and the build fails on any finding.

Run a fuzzer (command printed after build):

```bash
# Multi-process mode (recommended for long runs)
ASAN_OPTIONS="symbolize=1 detect_leaks=1" ./build-fuzzer/gs1encoders-fuzzer-ais -fork=3 corpus-ais

# Job mode
ASAN_OPTIONS="symbolize=1 detect_leaks=1" ./build-fuzzer/gs1encoders-fuzzer-ais \
    -jobs=$(nproc) -workers=$(nproc) corpus-ais
```

To build and seed the fuzzers and run each one briefly, as CI does, failing
if any reports a problem:

```bash
make -j $(nproc) fuzz                       # 20 seconds per fuzzer
make -j $(nproc) fuzz FUZZER_TIME=300       # Longer run
```

To regenerate seeds for an existing corpus, delete the corpus directory first.

**OSS-Fuzz**: the same five targets are continuously fuzzed by OSS-Fuzz. The
build logic lives in `maintenance/ossfuzz/build.sh`; the `google/oss-fuzz`
integration only delegates to it. That script must not select a compiler or
add warning flags, since OSS-Fuzz supplies `$CC`, `$CXX`, `$CFLAGS`,
`$CXXFLAGS` and `$LIB_FUZZING_ENGINE` in order to build each sanitizer and
fuzzing engine combination itself. It also emits the per-target seed corpus
zips and the `.options` files that cap generated input at `MAX_DATA+49`, the
largest length the data harnesses accept; the `syn` harness takes whole
dictionaries, so it has none. See `maintenance/README.md` for how to
test the integration locally.

**Fuzzer configuration**: Each fuzzer derives a configuration bitmask from the
input content (polynomial hash) to toggle options such as `permitUnknownAIs`,
`permitZeroSuppressedGTINinDLuris`, `includeDataTitlesInHRI`, validation
flags, and `addCheckDigit`. This explores the space of configuration
combinations without consuming input bytes.

**Round-trip invariant assertions**: The fuzzers verify invariants beyond
crash-freedom. For example, the DL fuzzer generates a GS1 Digital Link URI
from parsed data, feeds it back via `setDataStr`, and asserts that the
result is stable. This catches semantic bugs that don't manifest as memory
errors.

### JavaScript Tests

```bash
cd src/js-wasm
npm install
node --experimental-vm-modules node_modules/jest-cli/bin/jest.js
```

## Maintenance Tasks

### Sync Linters from gs1-syntax-dictionary

When the upstream gs1-syntax-dictionary project is updated:

```bash
cd src/c-lib
make syncsyntaxdict
```

This also regenerates `aitable.inc` from the Syntax Dictionary.

### Version Numbering

This project uses **Semantic Versioning** (SemVer) with MAJOR.MINOR.PATCH
format (e.g., `1.3.0`). This scheme is required to maintain parity with package
managers such as npm.

The version is defined in `CHANGES` and propagated to package manifests via
`make setversion`.

### Update Version Numbers

```bash
make -C src/c-lib setversion
```

This updates version in manifests such as `src/js-wasm/package.json` and
`src/java/build.xml` based on the version in `CHANGES`.

### Update Copyright Year

```bash
make -C src/c-lib copyright
```

### Generate Documentation

```bash
make -C src/c-lib docs           # All documentation
```

## CI/CD

GitHub Actions workflow (`.github/workflows/gs1encoders.yml`) runs:

- Linux CI with gcc (`-fanalyzer`) and clang (ASAN+LSAN+UBSAN, including the integer sanitizer)
- MemorySanitizer build (clang+MSAN) on Linux
- Valgrind memcheck on Linux
- Fuzzing (clang+ASAN+LSAN+UBSAN+libFuzzer): builds the fuzzers, seeds each corpus and runs each fuzzer briefly, failing on any finding;
  then again with a `GS1_ENCODERS_MAX_DATA` that differs from run to run
- 32-bit Linux CI with gcc and clang (sanitizers), including a brief run of each fuzzer
- Native arm64 Linux CI (`ubuntu-24.04-arm`, where plain `char` is unsigned) with gcc and clang (sanitizers),
  including the C++ wrapper tests and a brief run of each fuzzer
- `-O3` with link-time optimisation on Linux, with gcc and clang, each both as a release build (`-DNDEBUG`) and under UBSan
- Bare-metal Cortex-M (`arm-none-eabi-gcc`, where plain `char` is unsigned and enums are short): the library for M0+, M4, M7 and M33
  cores, and the test suite run under QEMU for M0+, M3, M4 and M7, and for M0+ with `GS1_ENCODERS_MAX_DATA=512`,
  the M0+ code running on an M3 since QEMU has no M0+ machine large enough, so unaligned accesses are not faulted as on an M0+;
  a CPU fault is reported with its address and fails the run, and a hung run is stopped by `CORTEX_M_TIMEOUT`
- Compile-time configuration macros: the test suite with each of `EXCLUDE_SYNTAX_DICTIONARY_LOADER` and `EXCLUDE_EMBEDDED_AI_TABLE`,
  and a check that defining both is rejected; the test suite with `GS1_ENCODERS_MAX_DATA` at its supported minimum of 512, at 95,
  the lowest value for which the buffer sizing is calculated, and at a value that differs from run to run, and a check that a
  library build below 512 is rejected
- Windows CI with MSVC (warnings-as-errors, x64 Release), plus the C library and its tests in x64 Debug, Win32 Debug and Win32 Release;
  the test harnesses print debug CRT reports and abort, since a dialog would hang the run
- macOS CI with clang (ASAN+UBSAN; no LSAN on macOS)
- C++17 wrapper test binary (`test-cpp`) under each of the above configurations, except MSAN which requires an instrumented C++ standard library
- Static analysis (scan-build, cppcheck, IWYU), and a check that the library has no writable global data, on which per-context thread safety depends
- Code coverage with a hard 100%-line-coverage gate (`lcov --fail-under-lines 100`); HTML report uploaded as an artifact
- ABI compatibility check vs the latest release tag (`abi-dumper` + `abi-compliance-checker`)
- Java wrapper tests on Linux, macOS, Windows
- Swift package tests on macOS
- WebAssembly + asm.js builds and Node.js tests, using the Emscripten release pinned by `EMSDK_VERSION`;
  the separate "Latest Emscripten" workflow runs the same builds and tests weekly with the latest release,
  indicating when the pin can be raised
- iOS and Android app builds

Jobs that run the test suite exercise it twice — once with `GS1_TEST_SYNDICT`
pointing at the external dictionary, once unset — so both the
Syntax-Dictionary load path and the embedded-AI-table path are covered per
platform/sanitizer.

Long shell blocks in the workflow wrap related commands in
`echo '::group::label'` / `echo '::endgroup::'` (PowerShell: `Write-Output`)
so the log viewer renders each test configuration as a labelled, collapsible
section.

Releases are created automatically when version tags are pushed.

### Super Linter

A separate workflow (`.github/workflows/superlinter.yml`) runs
[Super Linter](https://github.com/super-linter/super-linter) across the entire
codebase. Run it locally via Docker:

```bash
make -C src/c-lib superlinter
```

Disabled linters are configured in `.github/linters/superlinter-disabled.env`.
