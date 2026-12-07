## GS1 Barcode Syntax Engine {#mainpage}

### Overview

The GS1 Barcode Syntax Engine provides routines that support the processing of GS1
syntax data, including Application Identifier element strings and GS1
Digital Link URIs, whether these are provided in raw or human-friendly
format or as normalised scan data received from barcode readers.

The implementations are intended for use with GS1 standards and applications
and do not contain additional features that might be required for more
general use.

Within the GS1 Application Identifier system, structured data is represented
in different formats depending upon the context.

The data formats supported by this library are:

  * **Bracketed AI element strings**: Human-friendly rendition of AI data as a single string using numerical AIs.
  * **Unbracketed AI element strings**: Rendition of AI data that corresponds most directly to encoded barcode data.
  * **GS1 Digital Link URIs**
  * **Scan data**: The expected result of scanning a symbol with a barcode reader that has AIM symbologies identifiers enabled.
  * **Human Readable Interpretation (HRI)**: Human-friendly redition of the AI data contained within a symbol. This may also include Data Titles to present the AI data in the form of "mixed HRI/non-HRI text". (Output only.)

This following diagram shows how the library can be used for processing and
transformation of GS1 data, indicating which formats are accepted as input,
how barcode message data is generated and AI data extracted from the
provided input data, and how the given data can be output in various
formats.

| Data transformation: Inputs, outputs and buffers |
| :----------------------------------------------- |
| \image html input_output_buffers.svg width=1000px |

The above diagram highlights that conceptually the library contains two
internal "data buffers":

  * **Barcode message buffer:** This is populated with the raw message
    that would be borne by a GS1 barcode symbol that represents the input
    data, e.g. unbracketed AI syntax with FNC1 in first for regular AI
    element strings; plain string for a plain data or a GS1 Digital Link
    URI.

  * **Extracted AI buffer:** This contains the in-order AI data that was
    extracted from the input data.

The main operations of the library involve reading and updating the state of
these buffers.

### Embedded Use {#embedded-use}

The C library is suitable for embedded environments:

  * **Embedded environment ready:** Needs no operating system, file system,
    threads or console. With the Syntax Dictionary loader compiled out it
    requires only a minimal C library, such as newlib, and none of its
    formatted output functions. It is written in ISO C99
    (requiring an `int` of at least 32 bits) and regularly tested on Cortex-M3,
    M4 and M7 cores, and as Cortex-M0+ code on a Cortex-M3, including
    where plain `char` is unsigned and enums are short.
  * **No heap required:** When the caller provides the context storage,
    aligned as storage from `malloc()` is, and the embedded AI table is used,
    the library makes no heap allocations at all. Otherwise, no heap allocation
    occurs after initialisation, and heap management can be replaced with the
    user's own functions, or stubbed out so that the library needs no
    allocator at all. See [Heap-free build example](#heap-free-build).
  * **Bounded stack:** No recursion, variable-length arrays or `alloca`, and no
    function needs more than 2 KB of stack, so worst-case stack depth can be
    determined statically.
  * **ROM-able and re-entrant:** Constant data, including the embedded AI table,
    can be placed in flash. All state lives in a caller-owned context with no
    writable global data, so separate contexts can be used concurrently from
    different threads or tasks.
  * **Configurable footprint:** Buffers are tunable at compile time, allowing a
    threefold reduction in context size by trading off the longest accepted
    input. Either the Syntax Dictionary loader or the embedded AI table can be
    compiled out to reduce code size.

See [Compile-Time Configuration Macros](#compile-time-configuration-macros) for
the corresponding build options.

### Choose your API {#choose-your-api}

This documentation set covers two equivalent surfaces:

  * **@ref capi "C API"** — declared in `gs1encoders.h`. Free functions
    operating on an opaque ::gs1_encoder context. Pair with the
    ::gs1_encoder_init_opts_t structure for explicit initialisation control.
    Suitable for C and for C++ code that prefers to talk to the C ABI directly.

  * **@ref cppapi "C++ API"** — a header-based C++ wrapper (requires C++17 or
    later), declared in `gs1encoders.hpp` and rooted in the @ref gs1encoders
    namespace. Provides a fluent gs1encoders::InitOpts builder, idiomatic STL
    types (`std::string`, `std::vector`, `std::optional`) and a typed exception
    hierarchy. The wrapper compiles inline with no runtime overhead over the
    C API, and is distributed in the same package.

The two surfaces are interchangeable for any operation. The minimal example
below shows the same task — encode a bracketed AI element string as a GS1
Digital Link URI — written each way:

\code{.c}
// C
gs1_encoder *gs = gs1_encoder_init_ex(NULL, NULL);
gs1_encoder_setAIdataStr(gs, "(01)09521234543213(99)TESTING123");
printf("%s\n", gs1_encoder_getDLuri(gs, "https://example.com"));
gs1_encoder_free(gs);
\endcode

\code{.cpp}
// C++
gs1encoders::GS1Encoder gs;
gs.set_ai_data_str("(01)09521234543213(99)TESTING123");
std::cout << gs.get_dl_uri("https://example.com") << "\n";
\endcode

Pick the API that fits the surrounding code; the examples throughout this
page are given in both C and C++.

### Quick Start {#quick-start}

#### Building the C library

**On Unix/macOS:**

Build as a shared library:

    make -C src/c-lib -j `nproc` libshared

Or build as a static library:

    make -C src/c-lib -j `nproc` libstatic

**On Windows:**

Build using Visual Studio or from a Developer Command Prompt:

    msbuild src\gs1encoders.sln /t:gs1encoders /p:Configuration=Release /p:Platform=x64

This generates the library in `src\c-lib\build\library\x64\Release\gs1encoders.dll`.

#### Installing the library

**On Unix/macOS:**

    make -C src/c-lib install

This installs the shared and static libraries, the `gs1encoders.h` and
`gs1encoders.hpp` headers, and a `pkg-config` file. Set `PREFIX` (default
`/usr/local`), `LIBDIR` and `DESTDIR` as required.

Applications then obtain their compiler and linker flags without hard-coding
any paths:

    cc myapp.c `pkg-config --cflags --libs gs1encoders` -o myapp

The `pkg-config` file also carries the library version, so a build can require
a minimum release:

    pkg-config --atleast-version=1.4.1 gs1encoders

#### Running the examples

After building, you can exercise the library in two ways: a non-interactive
**C** program that walks through the API (`example.c`), and an interactive
**C++** console application (`gs1encoders-cpp-app.cpp`) that provides a menu for
testing different input formats and features.

**On Unix/macOS:**

C API example:

    make -C src/c-lib -j `nproc` example
    LD_LIBRARY_PATH=src/c-lib/build src/c-lib/build/gs1encoders-example.bin

C++ console application:

    make -C src/c-lib -j `nproc` app-cpp
    LD_LIBRARY_PATH=src/c-lib/build src/c-lib/build/gs1encoders-cpp-app.bin

**On Windows:**

The C++ console application is built as part of the solution:

    msbuild src\gs1encoders.sln /t:gs1encoders-cpp-app /p:Configuration=Release /p:Platform=x64
    src\c-lib\build\console-app-cpp\x64\Release\gs1encoders-cpp-app.exe

The C example has no Visual Studio project; compile it directly against the
library as shown in the *Using in your own C/C++ project* section below.

#### Using in your own C/C++ project

To use the library in your C/C++ project you must:

  1. Include `gs1encoders.h` (C) or `gs1encoders.hpp` (C++) in your source files
  2. Link against the library (`libgs1encoders.so`, `libgs1encoders.a`, `gs1encoders.dll`, or `gs1encoders.lib`)

**Note:** On Windows, `gs1encoders.dll` requires the
[Microsoft Visual C++ Redistributable](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist)
to be installed on the target system. The architecture (x86 or x64) must match
the platform used to build the library.

For a minimal example, create a source file as follows. Both versions use
the embedded AI table that is compiled into the library.

**C** (`myapp.c`):

\code{.c}
#include <stdio.h>
#include "gs1encoders.h"

int main(void) {
    gs1_encoder *gs = gs1_encoder_init_ex(NULL, NULL);
    if (!gs) return 1;

    if (!gs1_encoder_setAIdataStr(gs, "(01)09521234543213(99)TESTING123")) {
        printf("Error: %s\n", gs1_encoder_getErrMsg(gs));
        gs1_encoder_free(gs);
        return 1;
    }

    printf("GS1 Digital Link URI: %s\n", gs1_encoder_getDLuri(gs, "https://example.com"));

    gs1_encoder_free(gs);
    return 0;
}
\endcode

**C++** (`myapp.cpp`):

\code{.cpp}
#include <iostream>
#include "gs1encoders.hpp"

int main() {
    try {
        gs1encoders::GS1Encoder gs;
        gs.set_ai_data_str("(01)09521234543213(99)TESTING123");
        std::cout << "GS1 Digital Link URI: "
                  << gs.get_dl_uri("https://example.com") << "\n";
    } catch (const gs1encoders::GS1EncoderException &e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
\endcode

To load an external GS1 Syntax Dictionary file instead of using the embedded
AI table, supply initialisation options.

In C, populate a @ref gs1_encoder_init_opts_t and pass it to
gs1_encoder_init_ex():

  * @ref gs1_encoder_init_opts::syntaxDictionary — path to a Syntax Dictionary file; unset (the default) uses the embedded AI table.
  * @ref gs1_encoder_init_flags "gs1_encoder_iFALLBACK_ON_SYNDICT_ERROR" — fall back to the embedded AI table if the Syntax Dictionary cannot be loaded.
  * @ref gs1_encoder_init_flags "gs1_encoder_iNO_EMBEDDED" — refuse to use the embedded AI table (initialisation fails if no other AI table can be loaded).
  * @ref gs1_encoder_init_opts::status and @ref gs1_encoder_init_opts::msgBuf — receive the structured initialisation outcome and any error or warning message.

In C++, construct the gs1encoders::GS1Encoder from a gs1encoders::InitOpts
builder:

  * gs1encoders::InitOpts::syntax_dictionary() — path to a Syntax Dictionary file; unset (the default) uses the embedded AI table.
  * gs1encoders::InitOpts::fallback_on_syndict_error() — fall back to the embedded AI table if the Syntax Dictionary cannot be loaded.
  * gs1encoders::InitOpts::no_embedded() — refuse to use the embedded AI table (initialisation fails if no other AI table can be loaded).
  * initialisation failure throws gs1encoders::GS1EncoderGeneralException; any fallback warning is returned by gs1encoders::GS1Encoder::init_fallback_warning().

The following inverse example parses a GS1 Digital Link URI and reports the
extracted AI data, loading the Syntax Dictionary from a host filesystem path
and falling back to the embedded AI table if the file cannot be opened or
parsed.

**C** (`myapp.c`):

\code{.c}
#include <stdio.h>
#include "gs1encoders.h"

int main(void) {
    gs1_encoder_init_status_t status;
    char msg[256] = { 0 };

    gs1_encoder_init_opts_t opts = {
        .struct_size      = sizeof(gs1_encoder_init_opts_t),
        .flags            = gs1_encoder_iFALLBACK_ON_SYNDICT_ERROR,
        .syntaxDictionary = "/path/to/gs1-syntax-dictionary.txt",
        .status           = &status,
        .msgBuf           = msg,
        .msgBufSize       = sizeof(msg),
    };

    gs1_encoder *gs = gs1_encoder_init_ex(NULL, &opts);
    if (!gs) {
        if (*msg) printf("Init failed: %s\n", msg);
        return 1;
    }

    // status == GS1_ENCODERS_INIT_FALLBACK_TO_EMBEDDED_TABLE indicates the
    // dictionary file could not be loaded; msg carries the underlying error.
    if (status == GS1_ENCODERS_INIT_FALLBACK_TO_EMBEDDED_TABLE && *msg)
        printf("Init warning: %s\n", msg);

    if (!gs1_encoder_setDataStr(gs, "https://example.com/01/09521234543213?99=TESTING123")) {
        printf("Error: %s\n", gs1_encoder_getErrMsg(gs));
        gs1_encoder_free(gs);
        return 1;
    }

    printf("Extracted AIs: %s\n", gs1_encoder_getAIdataStr(gs));

    gs1_encoder_free(gs);
    return 0;
}
\endcode

**C++** (`myapp.cpp`):

In the wrapper, initialisation failures throw a
gs1encoders::GS1EncoderGeneralException (whose `.what()` carries the
underlying error message); on success, gs1encoders::GS1Encoder::init_fallback_warning()
returns the load-error message if the embedded AI table was used as a
fallback, or `std::nullopt` on plain success. The native context is freed
when the encoder object goes out of scope, so no manual cleanup is required.

\code{.cpp}
#include <iostream>
#include "gs1encoders.hpp"

int main() {
    try {
        gs1encoders::GS1Encoder gs(gs1encoders::InitOpts{}
            .syntax_dictionary("/path/to/gs1-syntax-dictionary.txt")
            .fallback_on_syndict_error(true));

        if (auto warning = gs.init_fallback_warning())
            std::cout << "Init warning: " << *warning << "\n";

        gs.set_data_str("https://example.com/01/09521234543213?99=TESTING123");
        std::cout << "Extracted AIs: " << gs.ai_data_str() << "\n";

    } catch (const gs1encoders::GS1EncoderException &e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
\endcode

**On Unix/macOS:**

Compile and link.

**C:**

    gcc myapp.c -I<path-to-gs1-syntax-engine>/src/c-lib -L<path-to-gs1-syntax-engine>/src/c-lib/build -lgs1encoders -o myapp

**C++:**

    g++ -std=c++17 myapp.cpp -I<path-to-gs1-syntax-engine>/src/c-lib -L<path-to-gs1-syntax-engine>/src/c-lib/build -lgs1encoders -o myapp

Run (same for both):

    LD_LIBRARY_PATH=<path-to-gs1-syntax-engine>/src/c-lib/build ./myapp

**On Windows:**

Compile and link.

**C:**

    cl myapp.c /I<path-to-gs1-syntax-engine>\src\c-lib <path-to-gs1-syntax-engine>\src\c-lib\build\library\x64\Release\gs1encoders.lib

**C++:**

    cl /std:c++17 /EHsc myapp.cpp /I<path-to-gs1-syntax-engine>\src\c-lib <path-to-gs1-syntax-engine>\src\c-lib\build\library\x64\Release\gs1encoders.lib

Run (same for both; ensure `gs1encoders.dll` is in the same directory or on PATH):

    myapp.exe


### Example Uses {#example-uses}

The following are examples of how to use the library.

\note
**C** — Using the library begins by initialising with
@ref gs1_encoder_init_ex() and ends by releasing with @ref gs1_encoder_free().
Unless otherwise specified, the getter functions return pointers to
per-instance storage managed by this library and therefore must not be freed
by the user; if their content must persist following a subsequent call to the
same instance then it must be copied to a user-managed buffer. Most of the
setter and action functions return a boolean indicating whether the function
was successful and write an error message that can be accessed with
@ref gs1_encoder_getErrMsg() in the event of failure; production code should
check the return value and, where relevant, do something appropriate which
might include rendering the error message to the user.

\note
**C++** — Using the library begins by constructing a gs1encoders::GS1Encoder,
whose destructor releases the native resources automatically when it goes out
of scope. The getter methods return owning `std::string` and `std::vector`
copies, so there are no lifetime caveats on returned values. The setter and
action methods report failure by throwing a gs1encoders::GS1EncoderException
(whose `what()` carries the error message), so the equivalent handling is a
`try`/`catch`.

\note
Error message strings are provided in the English language in a single file
that can be replaced at compile time.

Refer to the bundled examples — the C program `example.c` and the interactive
C++ console application `gs1encoders-cpp-app.cpp` — for complete, working
demonstrations of how to use this library.


#### GS1 AI data validation and extraction (including GS1 Digital Link)

The following code processes AI data input, validates it (reporting any
failures) and displays the extracted AIs if the validation succeeds.

**C:**

\code{.c}
gs1_encoder *ctx = gs1_encoder_init_ex(NULL, NULL);              // Create a new instance of the library

// gs1_encoder_setPermitUnknownAIs(ctx, true);          // Uncomment only if it is necessary to handle AIs
                                                        // that are not known to the library

// Input provided as a bracketed AI element string
//
bool ret = gs1_encoder_setAIdataStr(ctx, "(01)12312312312333(10)ABC123(99)TEST");

// Alternatively, the input may be given in the following formats:
//
// bool ret = gs1_encoder_setDataStr(ctx,               // Unbracketed element string, "^" = FNC1
//                "^011231231231233310ABC123^99TEST");
//
// bool ret = gs1_encoder_setDataStr(ctx,               // GS1 Digital Link URI
//                "https://example.com/01/12312312312333/10/ABC123/99/TEST");
//
// bool ret = gs1_encoder_setScanData(ctx,              // Barcode scan data, containing a "GS" (ASCII 0x1D) separator
//                "]Q3011231231231233310ABC123" "\x1D" "99TEST");

if (!ret) {
    printf("ERROR: %s\n", gs1_encoder_getErrMsg(ctx));  // Display a descriptive error message
    char *errMarkup = gs1_encoder_getErrMarkup(ctx);
    if (*errMarkup != '\0')                             // Display the invalid AI in the case of a Linting failure
        printf("Bad AI data: %s\n", errMarkup);
    abort();                                            // Finally, handle the error in an application-specific way
}

char **hri;
int numHRI = gs1_encoder_getHRI(ctx, &hri);             // Display the extracted AI data as HRI text
for (int i = 0; i < numHRI; i++) {
    printf("%s\n", hri[i]);
}

gs1_encoder_free(ctx);                                  // Release the instance of the library
\endcode

**C++:**

\code{.cpp}
gs1encoders::GS1Encoder gs;                                      // Create a new instance of the library

// gs.set_permit_unknown_ais(true);                              // Uncomment only if it is necessary to handle AIs
                                                                 // that are not known to the library

try {
    // Input provided as a bracketed AI element string
    //
    gs.set_ai_data_str("(01)12312312312333(10)ABC123(99)TEST");

    // Alternatively, the input may be given in the following formats:
    //
    // gs.set_data_str(                                          // Unbracketed element string, "^" = FNC1
    //     "^011231231231233310ABC123^99TEST");
    //
    // gs.set_data_str(                                          // GS1 Digital Link URI
    //     "https://example.com/01/12312312312333/10/ABC123/99/TEST");
    //
    // gs.set_scan_data(                                         // Barcode scan data, containing a "GS" (ASCII 0x1D) separator
    //     "]Q3011231231231233310ABC123" "\x1D" "99TEST");

} catch (const gs1encoders::GS1EncoderException &e) {
    std::cerr << "ERROR: " << e.what() << "\n";                  // Display a descriptive error message
    auto markup = gs.err_markup();
    if (!markup.empty())                                         // Display the invalid AI in the case of a Linting failure
        std::cerr << "Bad AI data: " << markup << "\n";
    std::abort();                                                // Finally, handle the error in an application-specific way
}

for (const auto &line : gs.hri()) {                              // Display the extracted AI data as HRI text
    std::cout << line << "\n";
}
\endcode


#### Converting an AI element string to barcode message data

In this example we process a bracketed AI element string to convert it into
barcode message data, suitable for carrying in a GS1 barcode symbol.

**C:**

\code{.c}
gs1_encoder *ctx = gs1_encoder_init_ex(NULL, NULL);

bool ret = gs1_encoder_setAIdataStr(ctx,        // Accept a bracketed AI element string
    "(01)12312312312333(10)ABC123(99)TEST");

if (!ret) {
    // Handle error and return
}

printf("%s\n", gs1_encoder_getDataStr(ctx));    // Render the barcode message buffer

gs1_encoder_free(ctx);
\endcode

**C++:**

\code{.cpp}
gs1encoders::GS1Encoder gs;

try {
    gs.set_ai_data_str(                          // Accept a bracketed AI element string
        "(01)12312312312333(10)ABC123(99)TEST");
} catch (const gs1encoders::GS1EncoderException &) {
    // Handle error and return
}

std::cout << gs.data_str() << "\n";              // Render the barcode message buffer
\endcode

\note
The barcode message data read and emitted by this library uses a harmonised
format that does not concern itself with internal encoding quirks of various
symbologies. In the harmonised barcode message data:
\note
  - A leading `^` always indicates GS1 Application Identifier syntax data,
  i.e. a notional FNC1 in first character position. (This is even true for
  DotCode in whose *internal encoding* the literal FNC1 non-data character
  may have an inverted meaning for certain messages depending upon their
  regular data content.)
  - A `^` at any other position represents a notional FNC1 non-data
  Application Identifier separator character. (This is even the case for QR
  Code in whose *internal encoding* a `%` character or `{GS}` character
  takes on the AI separator role typically assigned to the FNC1 non-data
  character, depending upon the effectuve encodation mode.)
\note
Additionally, barcode image encoder libraries have differing conventions for
how to input FNC1 characters, extending to whether it is necessary to be
explicit about the notional FNC1 character in the first position when
specifying a GS1 Application Identifier syntax symbol.
\note
Consequently, the barcode message data emitted by this library may need to
be post-processed to align to the specific requirements of whatever symbol
generation library is in use.


#### Barcode scan data processing

In this example we process scan data from a barcode reader to extract the AI
data.

**C:**

\code{.c}
gs1_encoder *ctx = gs1_encoder_init_ex(NULL, NULL);

// Disable validation of mandatory association between AIs if the symbol may
// be one of multiple on a label
gs1_encoder_setValidationEnabled(ctx, gs1_encoder_vREQUISITE_AIS, false);

bool ret = gs1_encoder_setScanData(ctx,
               "]Q3011231231231233310ABC123" "\x1D" "99TEST");

if (!ret) {
    // Handle error and return
}

char **hri;
int numHRI = gs1_encoder_getHRI(ctx, &hri);
for (int i = 0; i < numHRI; i++) {
    printf("%s\n", hri[i]);
}

// If it is necessary to know the "symbology" that was scanned then this can
// be read using gs1_encoder_getSym(), however note the caveats given in the
// description of gs1_encoder_setScanData()

gs1_encoder_free(ctx);
\endcode

**C++:**

\code{.cpp}
gs1encoders::GS1Encoder gs;

// Disable validation of mandatory association between AIs if the symbol may
// be one of multiple on a label
gs.set_validation_enabled(gs1encoders::Validation::RequisiteAIs, false);

try {
    gs.set_scan_data("]Q3011231231231233310ABC123" "\x1D" "99TEST");
} catch (const gs1encoders::GS1EncoderException &) {
    // Handle error and return
}

for (const auto &line : gs.hri()) {
    std::cout << line << "\n";
}

// If it is necessary to know the "symbology" that was scanned then this can
// be read via gs.sym(), however note the caveats given in the description
// of gs1encoders::GS1Encoder::set_scan_data
\endcode

\note
It is required that AIM Symbology Identifiers are enabled on the barcode
reader.

\note
It is assumed the scanned barcode message "survives the channel" intact,
i.e. that no character substitutions have been made by the reader, in
particular that any embedded FNC1 separator characters are correctly
represented by GS characters (ASCII 29). If this is not the case then the
scanned data should be pre-processed to meet this requirement.


### Compile-Time Configuration Macros {#compile-time-configuration-macros}

The following macros may be defined at compile time to enable or disable
optional features. When building with the supplied Makefile they are passed
via `EXTRA_CFLAGS`, for example:

```
make lib EXTRA_CFLAGS=-DEXCLUDE_SYNTAX_DICTIONARY_LOADER
```

`GS1_ENCODERS_ERR_LANG=<LANG>`
:  Used to specify alternative translation strings for error messages.
   Create a new header file named `tr_<LANG>.h` based on the existing
   `tr_EN.h` file.

`EXCLUDE_EMBEDDED_AI_TABLE`
:  Excludes the embedding a table of AI properties in order to reduce the
   size of the library. The table of AI definitions must be populated by
   parsing from the GS1 Syntax Dictionary instead, without falling back to
   the embedded instance.

`EXCLUDE_SYNTAX_DICTIONARY_LOADER`
:  Excludes functions for populating the table of AIs by parsing the GS1
   Syntax Dictionary. The AI definitions must be embedded for the library to
   function, i.e. this option is mutually exclusive of
   `EXCLUDE_EMBEDDED_AI_TABLE`.

`GS1_ENCODERS_MAX_DATA=<LENGTH>`
:  Sets the maximum length of the input data, which defaults to 8191. Input
   that is longer is rejected as too long. Each unit costs about 3 bytes of
   context, which is about 37 KB at the default and 12 KB at the minimum. The
   configured value is reported by gs1_encoder_getMaxDataStrLength().

   | Length       | Use case                                                                  |
   |--------------|---------------------------------------------------------------------------|
   | 512          | Minimum. A scanner that reads most forms of 2D content, and GS1 Digital Link URIs with short stems and few data attributes. |
   | 8191         | Default. Accepts the content of any barcode, the largest being a QR Code of 7089 digits, and any GS1 element string expressed normally. |
   | 12000        | A server that must accept any conformant GS1 Digital Link URI, however contrived. Percent-encoding can triple the length of AI values, and the longest encoded forms of the data attributes total under 10000 characters, plus the stem. |
   | 20000        | As above, but also permitting unknown AIs with the ::gs1_encoder_vUNKNOWN_AI_NOT_DL_ATTR validation disabled. A URI with 63 unknown AIs as data attributes, each with 90 percent-encoded characters, is about 17500 characters plus the stem. |
   | 65535        | Maximum, since the length of each value extracted from the input is held in 16 bits. |

`GS1_ENCODERS_CUSTOM_HEAP_MANAGEMENT_H=<CUSTOM_HEADER.h>`
:  Points to a file that declares alternative heap management routines via
   the `GS1_ENCODERS_CUSTOM_MALLOC`, `GS1_ENCODERS_CUSTOM_CALLOC`,
   `GS1_ENCODERS_CUSTOM_REALLOC` and `GS1_ENCODERS_CUSTOM_FREE` macros. See
   below for implementation details.

#### Custom heap management routines example

Define `GS1_ENCODERS_CUSTOM_HEAP_MANAGEMENT_H=my_alloc.h`.

Example declarations in `my_alloc.h`:

\code
#define GS1_ENCODERS_CUSTOM_MALLOC(sz) my_malloc(sz)
#define GS1_ENCODERS_CUSTOM_CALLOC(nm, sz) my_calloc(nm, sz)
#define GS1_ENCODERS_CUSTOM_REALLOC(p, sz) my_realloc(p, sz)
#define GS1_ENCODERS_CUSTOM_FREE(p) my_free(p)

void* my_malloc(size_t s);
void* my_calloc(size_t nm, size_t sz);
void* my_realloc(void *p, size_t sz);
void my_free(void *p);
\endcode

Example implementation:

\code
...

void* my_malloc(size_t s) {
        void* p = malloc(s);
        printf("*** MALLOC %zu => %p\n", s, p);
        return p;
}

void* my_calloc(size_t nm, size_t sz) {
        void* p = calloc(nm, sz);
        printf("*** CALLOC %zu %zu => %p\n", nm, sz, p);
        return p;
}

void* my_realloc(void *p, size_t sz) {
        void* q = realloc(p, sz);
        printf("*** REALLOC %p %zu => %p\n", p, sz, q);
        return q;
}

void my_free(void *p) {
        printf("*** FREE %p\n", p);
        free(p);
}

...
\endcode

\note
These routines configure the allocations made internally by the C library and
are selected when that library is built; the setting applies identically
whether you call the C API or the C++ wrapper. The routines must have C
linkage — if you implement them in a C++ translation unit, declare them
`extern "C"`. Note that these macros affect only the C library's internal
allocations; they do not intercept allocations made by the C++ standard-library
types that the wrapper returns.

#### Heap-free build example {#heap-free-build}

An application that has no heap can build the library to need no allocator.
Define `GS1_ENCODERS_CUSTOM_HEAP_MANAGEMENT_H=no-heap.h`, which names a header
supplied with the library whose routines fail every allocation, together with
`EXCLUDE_SYNTAX_DICTIONARY_LOADER`:

```
make libstatic EXTRA_CFLAGS='-DEXCLUDE_SYNTAX_DICTIONARY_LOADER -DGS1_ENCODERS_CUSTOM_HEAP_MANAGEMENT_H=no-heap.h'
```

The header contains:

\code
#define GS1_ENCODERS_CUSTOM_MALLOC(sz) ((void)(sz), NULL)
#define GS1_ENCODERS_CUSTOM_CALLOC(nm, sz) ((void)(nm), (void)(sz), NULL)
#define GS1_ENCODERS_CUSTOM_REALLOC(p, sz) ((void)(p), (void)(sz), NULL)
#define GS1_ENCODERS_CUSTOM_FREE(p) ((void)(p))
\endcode

The application must then provide the context storage to
gs1_encoder_init_ex(), which otherwise returns NULL. See
gs1_encoder_instanceSize() for an example using static storage.

\note
The library then makes no reference to `malloc()`, `calloc()`, `realloc()` or
`free()`, and the C library functions that it uses, such as `memcpy()` and
`strlen()`, do not allocate, so that with newlib, for example, the linked image
contains no allocator.
