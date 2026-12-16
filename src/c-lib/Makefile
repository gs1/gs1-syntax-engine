#
# GS1 Barcode Syntax Engine
#
# @author Copyright (c) 2021-2026 GS1 AISBL.
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
#
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#

.DEFAULT_GOAL := default

comma := ,

VERSION := $(shell egrep -m1 -o '^[[:digit:]]+\.[[:digit:]]+\.[[:digit:]]+' ../../CHANGES)

MAJOR = $(word 1,$(subst ., ,$(VERSION)))
MINOR = $(word 2,$(subst ., ,$(VERSION)))
PATCH = $(word 3,$(subst ., ,$(VERSION)))

NAME = gs1encoders

BUILD_DIR = build
ALL_BUILD_DIRS = build build-test build-fuzzer build-msan build-coverage build-wasm build-cortex-m


# Cross-build the unit tests for a Cortex-M core; set before ARCH is derived from CC
ifneq ($(filter test-cortex-m,$(MAKECMDGOALS)),)
CC = arm-none-eabi-gcc
AR = arm-none-eabi-ar
endif


ARCH := $(shell $(CC) -dumpmachine)
ifneq (, $(findstring darwin, $(ARCH)))
ARCH_OS := darwin
else ifneq (, $(findstring mingw, $(ARCH)))
ARCH_OS := windows
else ifneq (, $(findstring windows, $(ARCH)))
ARCH_OS := windows
else
ARCH_OS := linux
endif

# Bare-metal targets have no shared library, and position-independent code
# would move the AI table from flash to RAM-initialised .data.rel.ro
ifeq (, $(findstring -none-, $(ARCH)))
CFLAGS_PIC = -fPIC
endif


ifeq ($(DEBUG),yes)
DEBUG_CFLAGS = -DPRNT
endif

ifneq ($(filter test,$(MAKECMDGOALS)),)
BUILD_DIR = build-test
UNIT_TEST_CFLAGS = -DUNIT_TESTS -DGS1_ENCODERS_CUSTOM_HEAP_MANAGEMENT_H=test-heap.h -DGS1_LINTER_CUSTOM_GCP_LOOKUP_H=test-gcp-lookup.h
endif

# Unit tests on a Cortex-M core under QEMU, e.g. CORTEX_M_CPU="-mcpu=cortex-m7" CORTEX_M_MACHINE=mps2-an500
ifneq ($(filter test-cortex-m,$(MAKECMDGOALS)),)
BUILD_DIR = build-cortex-m
CORTEX_M_CPU ?= -mcpu=cortex-m3
CORTEX_M_MACHINE ?= mps2-an385
# Acutest has no bare-metal branch: it uses errno without including errno.h and leaves hosted helpers unused
UNIT_TEST_CFLAGS = -DUNIT_TESTS -DGS1_ENCODERS_CUSTOM_HEAP_MANAGEMENT_H=test-heap.h -DGS1_LINTER_CUSTOM_GCP_LOOKUP_H=test-gcp-lookup.h \
	$(CORTEX_M_CPU) -mthumb --specs=rdimon.specs -include errno.h -Wno-unused-parameter -Wno-unused-function \
	$(if $(GS1_TEST_SYNDICT),-DCORTEX_M_SYNDICT_ENV='"GS1_TEST_SYNDICT=$(GS1_TEST_SYNDICT)"')
TEST_LDFLAGS = -Wl,--section-start=.vectors=0 -Wl,--wrap=main $(BUILD_DIR)/$(CORTEX_M_SRC:.c=.o)
# Bounds a hung run, since each takes seconds; a fault is reported and fails the run
CORTEX_M_TIMEOUT ?= 300
TEST_RUN = timeout $(CORTEX_M_TIMEOUT) qemu-system-arm -M $(CORTEX_M_MACHINE) -nographic -monitor none -serial none \
	-semihosting-config enable=on,target=native,arg=test$(if $(TEST),$(comma)arg=$(TEST)) -kernel
endif

WASM_DIR = ../js-wasm
WASM_JS = $(BUILD_DIR)/gs1encoder-wasm.mjs
WASM_JS_DIST = $(WASM_DIR)/gs1encoder-wasm.mjs
WASM_WASM = $(WASM_JS:.mjs=.wasm)
WASM_WASM_DIST = $(WASM_JS_DIST:.mjs=.wasm)
WASM_OUT_FILES = $(WASM_JS) $(WASM_WASM)
WASM_DIST_FILES = $(WASM_JS_DIST) $(WASM_WASM_DIST)

ifeq ($(MAKECMDGOALS),wasm)
ifeq ($(JSONLY),yes)
WASM_OUT_FILES = $(WASM_JS)
WASM_DIST_FILES = $(WASM_JS_DIST)
endif
CC = emcc
CFLAGS_G =
CFLAGS_O = -O3
CFLAGS_V =
BUILD_DIR = build-wasm
LDFLAGS_WASM = -s MODULARIZE=1 -s EXPORT_NAME=createGS1encoderModule -s EXPORT_ES6=1 -s EXPORTED_RUNTIME_METHODS='["cwrap","getValue","setValue","UTF8ToString","stringToUTF8","lengthBytesUTF8","FS","NODEFS"]' -s EXPORTED_FUNCTIONS='["_malloc","_free"]' -s ALLOW_MEMORY_GROWTH=1 -lnodefs.js
else
CFLAGS_G = -g
CFLAGS_O = -O2
CFLAGS_V = -fvisibility=hidden
endif

ifneq ($(filter fuzz fuzzer fuzzer-% fuzzer-corpus-seeds,$(MAKECMDGOALS)),)
BUILD_DIR = build-fuzzer
SANITIZE = yes
FUZZER_SAN_OPT = ,fuzzer
FUZZER_CORPUS = corpus
endif


ifeq ($(SANITIZE),yes)

CC=clang
CXX=clang++
SAN_LDFLAGS = -fuse-ld=lld

# -fsanitize=integer also reports well-defined unsigned wraparound and implicit
# truncation, which are bugs wherever a value is accumulated.
# -fno-sanitize-recover: Abort on the first sanitizer report, so that tests fail
SAN_INTEGER = -fsanitize=integer -fno-sanitize-recover=all
ifeq ($(ARCH_OS), darwin)
# Leak detection is not supported on MacOS builds of LLVM
SAN_CFLAGS = -fsanitize=address,undefined$(FUZZER_SAN_OPT) $(SAN_INTEGER) -fno-omit-frame-pointer -fno-optimize-sibling-calls -O1
SAN_ENV = DEBUGINFOD_URLS= ASAN_OPTIONS="symbolize=1" LSAN_OPTIONS="fast_unwind_on_malloc=0:malloc_context_size=50" MallocNanoZone=0 ASAN_SYMBOLIZER_PATH="$(shell which llvm-symbolizer)"
FUZZER_LDLIBS = -L$(shell $(CC) --print-resource-dir)/../../c++ -lc++
else
SAN_CFLAGS = -fsanitize=address,leak,undefined$(FUZZER_SAN_OPT) $(SAN_INTEGER) -fno-omit-frame-pointer -fno-optimize-sibling-calls -O1
SAN_ENV = DEBUGINFOD_URLS= ASAN_OPTIONS="symbolize=1 detect_leaks=1" LSAN_OPTIONS="fast_unwind_on_malloc=0:malloc_context_size=50" ASAN_SYMBOLIZER_PATH="$(shell which llvm-symbolizer)"
endif

endif


# MemorySanitizer: detects reads of uninitialised memory.
# Mutually exclusive with ASAN so uses its own build directory.
#
#   make MSAN=yes test
#
ifeq ($(MSAN),yes)
CC=clang
BUILD_DIR = build-msan
SAN_LDFLAGS = -fuse-ld=lld
# Fortified calls such as __memcpy_chk are uninstrumented, so MSan would miss the bytes they initialise
SAN_CFLAGS = -fsanitize=memory -fsanitize-memory-track-origins=2 -fno-omit-frame-pointer -fno-optimize-sibling-calls -O1 -U_FORTIFY_SOURCE
SAN_ENV = MSAN_SYMBOLIZER_PATH="$(shell which llvm-symbolizer)"
endif


# Code coverage: builds with gcov instrumentation, runs tests and
# generates an HTML report via lcov/genhtml.
#
#   make coverage
#
ifeq ($(COVERAGE),yes)
BUILD_DIR = build-coverage
CFLAGS_O = -O0
COV_CFLAGS = --coverage
endif


ifeq ($(SLOW_TESTS),yes)
SLOW_TESTS_CFLAGS=-DSLOW_TESTS
endif


# Ratchet on each library function's stack frame. Not applied where the
# embedded unit tests or instrumentation inflate frames.
ifeq ($(UNIT_TEST_CFLAGS)$(SAN_CFLAGS)$(COV_CFLAGS),)
STACK_CFLAGS = -Wframe-larger-than=2048
endif


ifeq ($(ANALYZER),yes)
ANALYZER_CFLAGS = -fanalyzer
endif


# Casts that increase alignment fault on cores such as the Cortex-M0+, so warn on
# every target: GCC needs =strict for this, which Clang's -Wcast-align already does
CAST_ALIGN_CFLAGS := $(shell $(CC) -Werror -Wcast-align=strict -E -x c /dev/null >/dev/null 2>&1 && echo -Wcast-align=strict || echo -Wcast-align)


ifeq ($(ARCH_OS), darwin)
LIB_DYN_SUFFIX = dylib
LIB_STATIC_SUFFIX = a
BIN_SUFFIX = bin
LDLIBS = -lc
LDFLAGS =
LDFLAGS_SO = -shared -Wl,-install_name,lib$(NAME).$(LIB_DYN_SUFFIX).$(MAJOR)
LDFLAGS_APP_STATIC =
CFLAGS_FORTIFY =
NPROC = sysctl -n hw.ncpu
else ifeq ($(ARCH_OS), windows)
LIB_DYN_SUFFIX = dll
LIB_STATIC_SUFFIX = a
BIN_SUFFIX = exe
LDLIBS =
LDFLAGS = -s -Wl,--as-needed -Wl,-Bsymbolic-functions $(SAN_LDFLAGS)
LDFLAGS_SO = -shared -Wl,-soname,lib$(NAME).$(LIB_DYN_SUFFIX).$(MAJOR)
LDFLAGS_APP_STATIC = -s
CFLAGS_FORTIFY = -D_FORTIFY_SOURCE=2
NPROC = nproc
else
LIB_DYN_SUFFIX = so
LIB_STATIC_SUFFIX = a
BIN_SUFFIX = bin
LDLIBS = -lc
LDFLAGS = -s -Wl,--as-needed -Wl,-Bsymbolic-functions -Wl,-z,relro -Wl,-z,now $(SAN_LDFLAGS)
LDFLAGS_SO = -shared -Wl,-soname,lib$(NAME).$(LIB_DYN_SUFFIX).$(MAJOR)
LDFLAGS_APP_STATIC = -s
CFLAGS_FORTIFY = -D_FORTIFY_SOURCE=2
NPROC = nproc
endif

# Additional compiler flags, e.g. for the compile-time configuration macros.
#
#   make EXTRA_CFLAGS=-DEXCLUDE_SYNTAX_DICTIONARY_LOADER lib
#
EXTRA_CFLAGS =

CFLAGS = -std=c99 $(CFLAGS_G) $(CFLAGS_O) $(CFLAGS_FORTIFY) $(CFLAGS_V) -Wall -Wextra -Wconversion -Wformat=2 -Wshadow -Wdeclaration-after-statement -pedantic -Wundef -Wnull-dereference -Wstrict-prototypes -Wvla -Walloca $(CAST_ALIGN_CFLAGS) $(STACK_CFLAGS) -Werror -fstack-protector-strong -MMD $(CFLAGS_PIC) -DGS1_LINTER_ERR_STR_EN $(SAN_CFLAGS) $(COV_CFLAGS) $(ANALYZER_CFLAGS) $(UNIT_TEST_CFLAGS) $(DEBUG_CFLAGS) $(SLOW_TESTS_CFLAGS) $(EXTRA_CFLAGS)

TEST_BIN = $(BUILD_DIR)/$(NAME)-test.$(BIN_SUFFIX)

LIB_STATIC = $(BUILD_DIR)/lib$(NAME).$(LIB_STATIC_SUFFIX)

ifeq ($(ARCH_OS), windows)
LIB_SHARED = $(BUILD_DIR)/lib$(NAME).$(LIB_DYN_SUFFIX)
else
LIB_SHARED = $(BUILD_DIR)/lib$(NAME).$(LIB_DYN_SUFFIX).$(VERSION) $(BUILD_DIR)/lib$(NAME).$(LIB_DYN_SUFFIX) $(BUILD_DIR)/lib$(NAME).$(LIB_DYN_SUFFIX).$(MAJOR)
endif

PREFIX = /usr/local
LIBDIR = $(PREFIX)/lib

# ldconfig refreshes the shared library cache of the running system, which is
# meaningless for a staged install and unavailable other than on Linux
LDCONFIG = :
ifeq ($(ARCH_OS), linux)
ifeq ($(DESTDIR),)
LDCONFIG = ldconfig
endif
endif

EXAMPLE_SRC = example.c
EXAMPLE_BIN = $(BUILD_DIR)/$(NAME)-example.$(BIN_SUFFIX)

APP_CPP_SRC = gs1encoders-cpp-app.cpp
APP_CPP_BIN = $(BUILD_DIR)/$(NAME)-cpp-app.$(BIN_SUFFIX)
APP_CPP_STATIC = $(BUILD_DIR)/$(NAME)-cpp-static.$(BIN_SUFFIX)

# Bake libstdc++/libgcc into the standalone C++ binary so the released
# Linux asset runs on distros whose system libstdc++ is older than the
# build runner's.
ifeq ($(ARCH_OS), linux)
LDFLAGS_APP_CPP_STATIC = -static-libstdc++ -static-libgcc
endif

TEST_SRC = gs1encoders-test.c
TEST_OBJ = $(BUILD_DIR)/$(TEST_SRC:.c=.o)

CPP_TEST_SRC = gs1encoders-cpp-test.cpp
CPP_TEST_BIN = $(BUILD_DIR)/$(NAME)-cpp-test.$(BIN_SUFFIX)

CORTEX_M_SRC = test-cortex-m.c
TEST_SUPPORT_SRCS = $(wildcard test-*.c)

LINTER_TEST_SRC = syntax/gs1syntaxdictionary-test.c
LINTER_TEST_OBJ = $(BUILD_DIR)/$(LINTER_TEST_SRC:.c=.o)
LINTER_TEST_BIN = $(BUILD_DIR)/gs1syntaxdictionary-test.$(BIN_SUFFIX)
SYNTAX_OBJS = $(filter $(BUILD_DIR)/syntax/%,$(OBJS))

FUZZER_PREFIX = $(NAME)-fuzzer-
FUZZER_SRCS = gs1encoders-fuzzer-ais.c gs1encoders-fuzzer-data.c gs1encoders-fuzzer-dl.c gs1encoders-fuzzer-scandata.c gs1encoders-fuzzer-syn.c
FUZZER_OBJS = $(addprefix $(BUILD_DIR)/, $(FUZZER_SRCS:.c=.o))
FUZZER_NAMES = $(patsubst gs1encoders-fuzzer-%.c,%,$(FUZZER_SRCS))
# Longest input the data harnesses accept, MAX_DATA+49, which exceeds libFuzzer's default -max_len of 4096;
# make fuzz also disables -len_control, which would otherwise ramp up to it too slowly for brief runs.
# The syn harness takes whole dictionaries, so its limit is left to libFuzzer, which allows the largest seed
FUZZER_MAX_LEN = $(shell echo $$(( $$(printf '\043include "enc-private.h"\nMAX_DATA\n' | $(CC) $(EXTRA_CFLAGS) -E -P -I. -x c - | tail -n 1) + 49 )))
FUZZER_BINS = $(addprefix $(BUILD_DIR)/$(FUZZER_PREFIX),$(FUZZER_NAMES))

FUZZER_CORPUS_PREFIX = corpus-
FUZZER_CORPUSES = $(addsuffix /,$(addprefix $(FUZZER_CORPUS_PREFIX),$(FUZZER_NAMES)))
FUZZER_SEED_SOURCES = *test*.c dl.c ai.c scandata.c syn.c

ALL_SRCS = $(wildcard *.c) $(wildcard syntax/*.c)
SRCS = $(filter-out $(EXAMPLE_SRC) $(TEST_SRC) $(LINTER_TEST_SRC) $(TEST_SUPPORT_SRCS) $(FUZZER_SRCS), $(ALL_SRCS))
OBJS = $(addprefix $(BUILD_DIR)/, $(SRCS:.c=.o))
DEPS = $(addprefix $(BUILD_DIR)/, $(ALL_SRCS:.c=.d)) $(FUZZER_OBJS:.o=.d)


#
#  General goals
#

#
#  Objects are invalidated whenever the toolchain or the compiler flags
#  change, since goals such as SANITIZE=yes share a build directory with
#  plain builds yet produce objects that cannot be linked together
#
BUILD_FLAGS = $(CC) $(CFLAGS)
BUILD_FLAGS_STAMP = $(BUILD_DIR)/.build-flags

#
#  Coverage deliberately builds one directory twice under differing flags so
#  that the gcov counters of both runs accumulate; recompiling in between
#  would discard the counters of the first
#
ifneq ($(COVERAGE),yes)
BUILD_FLAGS_DEP = $(BUILD_FLAGS_STAMP)
endif

.PHONY: FORCE
FORCE:

$(BUILD_FLAGS_STAMP): FORCE | $(BUILD_DIR)/
	@echo '$(BUILD_FLAGS)' | cmp -s - $@ || echo '$(BUILD_FLAGS)' > $@

$(BUILD_DIR)/syntax/:
	mkdir -p $@

$(BUILD_DIR)/syntax/%.o: syntax/%.c $(BUILD_FLAGS_DEP) | $(BUILD_DIR)/syntax/
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/:
	mkdir -p $@

$(BUILD_DIR)/%.o: %.c $(BUILD_FLAGS_DEP) | $(BUILD_DIR)/
	$(CC) $(CFLAGS) -c $< -o $@


#
#  Shared library
#
ifeq ($(ARCH_OS), windows)

$(BUILD_DIR)/lib$(NAME).$(LIB_DYN_SUFFIX): $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) $(LDFLAGS_SO) $(LDLIBS) $^ -o $@

else

$(BUILD_DIR)/lib$(NAME).$(LIB_DYN_SUFFIX): $(BUILD_DIR)/lib$(NAME).$(LIB_DYN_SUFFIX).$(VERSION) $(BUILD_DIR)/lib$(NAME).$(LIB_DYN_SUFFIX).$(MAJOR)
	ln -sf $(notdir $<) $@

$(BUILD_DIR)/lib$(NAME).$(LIB_DYN_SUFFIX).$(MAJOR): $(BUILD_DIR)/lib$(NAME).$(LIB_DYN_SUFFIX).$(VERSION)
	ln -sf $(notdir $<) $@

$(BUILD_DIR)/lib$(NAME).$(LIB_DYN_SUFFIX).$(VERSION): $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) $(LDFLAGS_SO) $(LDLIBS) $^ -o $@

endif


#
#  pkg-config metadata, regenerated so that it always reflects PREFIX,
#  LIBDIR and the version currently being built
#
$(BUILD_DIR)/$(NAME).pc: $(NAME).pc.in FORCE | $(BUILD_DIR)/
	sed -e 's|@PREFIX@|$(PREFIX)|g' \
	    -e 's|@LIBDIR@|$(LIBDIR)|g' \
	    -e 's|@VERSION@|$(VERSION)|g' \
	    $< > $@


#
#  Static library
#
$(BUILD_DIR)/lib$(NAME).$(LIB_STATIC_SUFFIX): $(OBJS)
	$(AR) crs $@ $^


#
#  C API example built to use shared library
#
$(EXAMPLE_BIN): $(BUILD_DIR)/lib$(NAME).$(LIB_DYN_SUFFIX) $(EXAMPLE_SRC)
	$(CC) $(CFLAGS) $(LDFLAGS_APP_STATIC) $(EXAMPLE_SRC) -o $@ -L$(BUILD_DIR) -l$(NAME)


#
#  Test binary
#
$(TEST_BIN): $(OBJS) $(TEST_OBJ) $(filter %.o,$(TEST_LDFLAGS))
	$(CC) $(CFLAGS) $(OBJS) $(TEST_OBJ) $(TEST_LDFLAGS) -o $(TEST_BIN)


#
#  Linter test binary (mirrors gs1-syntax-dictionary upstream)
#
$(LINTER_TEST_BIN): $(SYNTAX_OBJS) $(LINTER_TEST_OBJ) $(filter %.o,$(TEST_LDFLAGS))
	$(CC) $(CFLAGS) $(SYNTAX_OBJS) $(LINTER_TEST_OBJ) $(TEST_LDFLAGS) -o $(LINTER_TEST_BIN)


#
#  WASM JS
#
ifeq ($(JSONLY),yes)
# Link for wasm, then translate the wasm to JavaScript with binaryen's wasm2js, since emcc's WASM=0 is deprecated (emscripten-core/emscripten#27608)
WASM2JS_DIR = $(BUILD_DIR)/wasm2js
WASM2JS_GLUE = $(WASM2JS_DIR)/gs1encoder-wasm.mjs
BINARYEN_BIN = $(shell em-config BINARYEN_ROOT)/bin
# Full path, since emsdk's PATH can contain a node directory that make would try to execute
NODE = $(shell command -v node)

$(WASM2JS_GLUE): $(OBJS) wasm2js-pre.js
	@mkdir -p $(WASM2JS_DIR)
	$(CC) $(CFLAGS) $(LDFLAGS_WASM) --pre-js wasm2js-pre.js $(LDLIBS) $(OBJS) -o $@

$(WASM_JS): $(WASM2JS_GLUE) wasm2js-assemble.mjs
	$(BINARYEN_BIN)/wasm2js --emscripten -O --all-features $(WASM2JS_GLUE:.mjs=.wasm) -o $(WASM2JS_DIR)/wasm2js.js
	$(BINARYEN_BIN)/wasm-dis $(WASM2JS_GLUE:.mjs=.wasm) -o $(WASM2JS_DIR)/gs1encoder-wasm.wat
	$(NODE) wasm2js-assemble.mjs $(WASM2JS_DIR)/gs1encoder-wasm.wat $(WASM2JS_DIR)/wasm2js.js $(WASM2JS_GLUE) $(shell em-config EMSCRIPTEN_ROOT)/tools/js_optimizer.py $@
else
$(WASM_JS): $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS_WASM) $(LDLIBS) $^ -o $@
endif


#
#  Fuzzer binaries
#

$(FUZZER_CORPUS_PREFIX)ais/:
	mkdir -p $@

$(BUILD_DIR)/$(FUZZER_PREFIX)ais: $(OBJS) $(BUILD_DIR)/$(FUZZER_PREFIX)ais.o
	$(CC) $(CFLAGS) $(FUZZER_LDLIBS) $(OBJS) $(BUILD_DIR)/$(FUZZER_PREFIX)ais.o -o $(BUILD_DIR)/$(FUZZER_PREFIX)ais

$(FUZZER_CORPUS_PREFIX)data/:
	mkdir -p $@

$(BUILD_DIR)/$(FUZZER_PREFIX)data: $(OBJS) $(BUILD_DIR)/$(FUZZER_PREFIX)data.o
	$(CC) $(CFLAGS) $(FUZZER_LDLIBS) $(OBJS) $(BUILD_DIR)/$(FUZZER_PREFIX)data.o -o $(BUILD_DIR)/$(FUZZER_PREFIX)data

$(FUZZER_CORPUS_PREFIX)dl/:
	mkdir -p $@

$(BUILD_DIR)/$(FUZZER_PREFIX)dl: $(OBJS) $(BUILD_DIR)/$(FUZZER_PREFIX)dl.o
	$(CC) $(CFLAGS) $(FUZZER_LDLIBS) $(OBJS) $(BUILD_DIR)/$(FUZZER_PREFIX)dl.o -o $(BUILD_DIR)/$(FUZZER_PREFIX)dl


$(FUZZER_CORPUS_PREFIX)scandata/:
	mkdir -p $@

$(BUILD_DIR)/$(FUZZER_PREFIX)scandata: $(OBJS) $(BUILD_DIR)/$(FUZZER_PREFIX)scandata.o
	$(CC) $(CFLAGS) $(FUZZER_LDLIBS) $(OBJS) $(BUILD_DIR)/$(FUZZER_PREFIX)scandata.o -o $(BUILD_DIR)/$(FUZZER_PREFIX)scandata


$(FUZZER_CORPUS_PREFIX)syn/:
	mkdir -p $@

$(BUILD_DIR)/$(FUZZER_PREFIX)syn: $(OBJS) $(BUILD_DIR)/$(FUZZER_PREFIX)syn.o
	$(CC) $(CFLAGS) $(FUZZER_LDLIBS) $(OBJS) $(BUILD_DIR)/$(FUZZER_PREFIX)syn.o -o $(BUILD_DIR)/$(FUZZER_PREFIX)syn


#
#  Utility targets
#
.PHONY: default
default: lib app-cpp-static

.PHONY: all
all: lib app-cpp app-cpp-static example

.PHONY: lib
lib: libshared libstatic

.PHONY: libshared
libshared: $(LIB_SHARED)

.PHONY: libstatic
libstatic: $(LIB_STATIC)

.PHONY: example
example: $(EXAMPLE_BIN)

.PHONY: app-cpp
app-cpp: $(APP_CPP_BIN)

.PHONY: app-cpp-static
app-cpp-static: $(APP_CPP_STATIC)

.PHONY: .wasm
wasm: $(WASM_JS)
	@cp -f $(WASM_OUT_FILES) $(WASM_DIR)/

.PHONY: test
# Runs both test binaries as $(1)<binary>$(2); a TEST need only be in one of them, since the other exits 2 for an unrecognised name
define RUN_TEST_BINS
	found=; for bin in $(TEST_BIN) $(LINTER_TEST_BIN); do \
		rc=0; $(1)$$bin$(2) || rc=$$?; \
		if [ $$rc -eq 0 ]; then found=1; elif [ $$rc -ne 2 ] || [ -z "$(TEST)" ]; then exit $$rc; fi; \
	done; [ -n "$$found" ]
endef

test: $(TEST_BIN) $(LINTER_TEST_BIN)
	$(call RUN_TEST_BINS,$(SAN_ENV) ./, $(TEST))

# Build the unit tests for a Cortex-M core and run them under QEMU, with semihosting
.PHONY: test-cortex-m
test-cortex-m: $(TEST_BIN) $(LINTER_TEST_BIN)
	$(call RUN_TEST_BINS,$(TEST_RUN) ,)

# Build and run the C++ wrapper test suite against the in-tree shared library.
.PHONY: test-cpp
test-cpp: $(CPP_TEST_BIN)
	LD_LIBRARY_PATH=$(BUILD_DIR):$$LD_LIBRARY_PATH \
	DYLD_LIBRARY_PATH=$(BUILD_DIR):$$DYLD_LIBRARY_PATH \
	./$(CPP_TEST_BIN)

CXX ?= g++
CXXFLAGS_CPP_TEST = -std=c++17 -g -O2 -Wall -Wextra -pedantic -Werror -I. $(SAN_CFLAGS)

$(CPP_TEST_BIN): $(LIB_SHARED) $(CPP_TEST_SRC) gs1encoders.h gs1encoders.hpp acutest.h
	$(CXX) $(CXXFLAGS_CPP_TEST) $(CPP_TEST_SRC) -o $@ -L$(BUILD_DIR) -l$(NAME)

$(APP_CPP_BIN): $(LIB_SHARED) $(APP_CPP_SRC) gs1encoders.h gs1encoders.hpp
	$(CXX) $(CXXFLAGS_CPP_TEST) $(APP_CPP_SRC) -o $@ -L$(BUILD_DIR) -l$(NAME)

$(APP_CPP_STATIC): $(OBJS) $(APP_CPP_SRC) gs1encoders.h gs1encoders.hpp
	$(CXX) $(CXXFLAGS_CPP_TEST) $(LDFLAGS) $(LDFLAGS_APP_CPP_STATIC) $(OBJS) $(APP_CPP_SRC) -o $@

# Run the Swift binding test suite via Docker. The Swift Package builds the
# C library itself, so this is end-to-end. The dictionary file is staged into
# the test bundle source dir per the Package.swift "resources:" declaration.
# Uses a test-specific SPM build path so this run does not collide with any
# cache left behind by docs-swift (which uses a different Swift toolchain).
.PHONY: test-swift
test-swift:
	cp -f gs1-syntax-dictionary.txt ../swift/Tests/GS1EncodersTests/
	docker run --rm -v $$(pwd)/../..:/src -w /src/src/swift \
	    -u $$(id -u):$$(id -g) swift:6.0 \
	    swift test --build-path .build-test

# Regenerate the gs1encoders-swift distribution package (see maintenance/sync-swift-package.sh).
SWIFT_DIST ?= ../gs1encoders-swift
.PHONY: swift-dist
swift-dist:
	../../maintenance/sync-swift-package.sh "$(SWIFT_DIST)"

# Run the .NET binding test suite on Linux via Docker. Depends on the local
# Linux shared library; the csproj is cross-platform aware and stages
# libgs1encoders.so as libgs1encoders.dll in the test output dir.
.PHONY: test-cs
test-cs: lib
	docker run --rm -v $$(pwd)/../..:/src \
	    -e HOME=/tmp -u $$(id -u):$$(id -g) \
	    mcr.microsoft.com/dotnet/sdk:8.0 \
	    bash -c "cd /src/src/dotnet-test && dotnet test --nologo"

.PHONY: coverage
coverage:
	$(MAKE) COVERAGE=yes SLOW_TESTS=yes test
	$(MAKE) COVERAGE=yes test-cpp
	lcov --capture --directory build-coverage \
		--output-file build-coverage/coverage.info
	lcov --remove build-coverage/coverage.info \
		--ignore-errors unused \
		'*/gs1encoders-test.c' \
		'*/gs1encoders-cpp-test.cpp' '*/gs1encoders-cpp-app.cpp' \
		'*/gs1syntaxdictionary-test.c' \
		'*/acutest.h' '*/test-heap.h' '*/unittest.h' \
		--output-file build-coverage/coverage.info
	genhtml build-coverage/coverage.info \
		--output-directory build-coverage/coverage-report
	@echo
	@echo "Coverage report: build-coverage/coverage-report/index.html"

# Run an input file, or each file in a directory, through a fuzzer once, failing on any finding
FUZZER_RUN_INPUTS = $(SAN_ENV) $(1) -runs=0 "$(2)"

# Generate seeds for a specific fuzzer (internal target)
.PHONY: fuzzer-corpus-seeds-%
fuzzer-corpus-seeds-%: $(BUILD_DIR)/$(FUZZER_PREFIX)% | $(FUZZER_CORPUS_PREFIX)%/
	@corpus_dir="$(FUZZER_CORPUS_PREFIX)$*" && \
	if [ -z "$$(ls -A $$corpus_dir 2>/dev/null)" ]; then \
		temp_dir="$$(mktemp -d)" && \
		awk ' \
		{ \
			# Extract all quoted strings from each line \
			while (match($$0, /"[^"\\\\]*(\\\.[^"\\\\]*)*"/)) { \
				str = substr($$0, RSTART, RLENGTH); \
				$$0 = substr($$0, RSTART + RLENGTH); \
				# Remove surrounding quotes \
				gsub(/^"|"$$/, "", str); \
				# Unescape common sequences \
				gsub(/\\\\"/, "\"", str); gsub(/\\\\\\\\/, "\\\\", str); \
				# Skip empty strings \
				if (length(str) > 0 && !seen[str]++) { \
					filename = sprintf("'"$$temp_dir"'/seeds-%05d", ++count); \
					printf "%s", str > filename; \
					close(filename); \
				} \
			} \
		}' $(FUZZER_SEED_SOURCES) 2>/dev/null && \
		if [ -n "$$(ls $$temp_dir/seeds-* 2>/dev/null)" ]; then \
			echo "Running extracted strings through the $* fuzzer" && \
			{ $(call FUZZER_RUN_INPUTS,$(BUILD_DIR)/$(FUZZER_PREFIX)$*,$$temp_dir) || { echo "Seeds retained in $$temp_dir"; exit 1; }; } && \
			echo "Merging extracted strings into $$corpus_dir" && \
			$(SAN_ENV) $(BUILD_DIR)/$(FUZZER_PREFIX)$* -merge=1 "$$corpus_dir" "$$temp_dir" >/dev/null 2>&1; \
		fi && \
		rm -rf "$$temp_dir"; \
	else \
		echo "Corpus $$corpus_dir already exists, skipping seed generation"; \
	fi

# The Syntax Dictionary itself is the natural seed for the syn fuzzer; the
# generic quoted-string extraction would not yield a loadable dictionary.
.PHONY: fuzzer-corpus-seeds-syn
fuzzer-corpus-seeds-syn: $(BUILD_DIR)/$(FUZZER_PREFIX)syn | $(FUZZER_CORPUS_PREFIX)syn/
	@corpus_dir="$(FUZZER_CORPUS_PREFIX)syn" && \
	if [ -z "$$(ls -A $$corpus_dir 2>/dev/null)" ]; then \
		echo "Running the Syntax Dictionary through the syn fuzzer" && \
		$(call FUZZER_RUN_INPUTS,$(BUILD_DIR)/$(FUZZER_PREFIX)syn,gs1-syntax-dictionary.txt) && \
		echo "Seeding $$corpus_dir with the Syntax Dictionary" && \
		cp gs1-syntax-dictionary.txt "$$corpus_dir/seed-syntax-dictionary"; \
	else \
		echo "Corpus $$corpus_dir already exists, skipping seed generation"; \
	fi

.PHONY: fuzzer-corpus-seeds
fuzzer-corpus-seeds: $(addprefix fuzzer-corpus-seeds-,$(FUZZER_NAMES))

.PHONY: $(addprefix fuzzer-,$(FUZZER_NAMES))
$(addprefix fuzzer-,$(FUZZER_NAMES)): fuzzer-%: $(BUILD_DIR)/$(FUZZER_PREFIX)% fuzzer-corpus-seeds-% | $(FUZZER_CORPUS_PREFIX)%/
	@echo
	@echo "Start $* fuzzer as follows:"
	@echo
	@maxlen=-max_len=$(FUZZER_MAX_LEN); [ "$*" != syn ] || maxlen=; \
	echo '$(SAN_ENV)' $(BUILD_DIR)/$(FUZZER_PREFIX)$* $$maxlen -jobs=`$(NPROC)` -workers=`$(NPROC)` $(FUZZER_CORPUS_PREFIX)$*
	@echo

.PHONY: fuzzer
fuzzer: $(FUZZER_BINS) | $(FUZZER_CORPUSES) fuzzer-corpus-seeds
	@echo
	@echo "Start fuzzing as follows:"
	@echo
	@for name in $(FUZZER_NAMES) ; do \
		maxlen=-max_len=$(FUZZER_MAX_LEN); [ "$$name" != syn ] || maxlen=; \
		echo '$(SAN_ENV)' $(BUILD_DIR)/$(FUZZER_PREFIX)$$name $$maxlen -jobs=`$(NPROC)` -workers=`$(NPROC)` $(FUZZER_CORPUS_PREFIX)$$name ; echo ; \
	done
	@echo

#
#  Run each fuzzer for FUZZER_TIME seconds from its seeded corpus, several at
#  once, failing if any of them reports a problem. -timeout bounds the time
#  spent on any single input, which -max_total_time does not interrupt.
#
#    make fuzz [FUZZER_TIME=20]
#
FUZZER_TIME = 20

.PHONY: fuzz
fuzz: $(FUZZER_BINS) fuzzer-corpus-seeds | $(FUZZER_CORPUSES)
	@printf '%s\n' $(FUZZER_NAMES) | xargs -n 1 -P `$(NPROC)` sh -c ' \
		log=$(BUILD_DIR)/fuzz-$$1.log; \
		maxlen=-max_len=$(FUZZER_MAX_LEN); [ "$$1" != syn ] || maxlen=; \
		echo "Fuzzing $$1 for $(FUZZER_TIME)s"; \
		$(SAN_ENV) $(BUILD_DIR)/$(FUZZER_PREFIX)$$1 $(FUZZER_CORPUS_PREFIX)$$1 \
			-max_total_time=$(FUZZER_TIME) $$maxlen -len_control=0 -timeout=10 > "$$log" 2>&1 && exit 0; \
		cat "$$log"; exit 1' _

.PHONY: clean
clean:
	$(RM) -r $(ALL_BUILD_DIRS)
	$(RM) $(WASM_DIST_FILES) *.gcov

.PHONY: clean-test
clean-test:
	$(RM) -r build-test

.PHONY: clean-fuzzer
clean-fuzzer:
	$(RM) -r build-fuzzer

.PHONY: clean-msan
clean-msan:
	$(RM) -r build-msan

.PHONY: clean-coverage
clean-coverage:
	$(RM) -r build-coverage

.PHONY: clean-fuzzer-corpus
clean-fuzzer-corpus:
	$(RM) -r $(FUZZER_CORPUSES)

.PHONY: clean-wasm
clean-wasm:
	$(RM) -r build-wasm
	$(RM) $(WASM_DIST_FILES)

.PHONY: install
install: install-static install-shared

.PHONY: install-headers
install-headers:
	install -d $(DESTDIR)$(PREFIX)/include
	install -m 0644 $(NAME).h   $(DESTDIR)$(PREFIX)/include
	install -m 0644 $(NAME).hpp $(DESTDIR)$(PREFIX)/include

.PHONY: install-pkgconfig
install-pkgconfig: $(BUILD_DIR)/$(NAME).pc
	install -d $(DESTDIR)$(LIBDIR)/pkgconfig
	install -m 0644 $(BUILD_DIR)/$(NAME).pc $(DESTDIR)$(LIBDIR)/pkgconfig

.PHONY: install-static
install-static: libstatic install-headers install-pkgconfig
	install -d $(DESTDIR)$(LIBDIR)
	install -m 0644 $(BUILD_DIR)/lib$(NAME).$(LIB_STATIC_SUFFIX) $(DESTDIR)$(LIBDIR)

.PHONY: install-shared
install-shared: libshared install-headers install-pkgconfig
	install -d $(DESTDIR)$(LIBDIR)
	install -m 0644 $(BUILD_DIR)/lib$(NAME).$(LIB_DYN_SUFFIX).$(VERSION) $(DESTDIR)$(LIBDIR)
	ln -sf lib$(NAME).$(LIB_DYN_SUFFIX).$(VERSION) $(DESTDIR)$(LIBDIR)/lib$(NAME).$(LIB_DYN_SUFFIX).$(MAJOR)
	ln -sf lib$(NAME).$(LIB_DYN_SUFFIX).$(VERSION) $(DESTDIR)$(LIBDIR)/lib$(NAME).$(LIB_DYN_SUFFIX)
	-$(LDCONFIG)

.PHONY: uninstall
uninstall:
	$(RM) $(DESTDIR)$(PREFIX)/include/$(NAME).h
	$(RM) $(DESTDIR)$(PREFIX)/include/$(NAME).hpp
	$(RM) $(DESTDIR)$(LIBDIR)/lib$(NAME).$(LIB_DYN_SUFFIX).$(VERSION)
	$(RM) $(DESTDIR)$(LIBDIR)/lib$(NAME).$(LIB_DYN_SUFFIX).$(MAJOR)
	$(RM) $(DESTDIR)$(LIBDIR)/lib$(NAME).$(LIB_DYN_SUFFIX)
	$(RM) $(DESTDIR)$(LIBDIR)/lib$(NAME).$(LIB_STATIC_SUFFIX)
	$(RM) $(DESTDIR)$(LIBDIR)/pkgconfig/$(NAME).pc
	-$(LDCONFIG)

.PHONY: docs-clib
docs-clib:
	../../maintenance/docker/c-docs/docker-build.sh
	cp ../../maintenance/docker/c-docs/build/*.html ../../docs/
	cp ../../maintenance/docker/c-docs/build/input_output_buffers.svg ../../docs/
	cp ../../maintenance/docker/c-docs/build/*.css ../../docs/
	cp ../../maintenance/docker/c-docs/build/*.js ../../docs/
	cp ../../maintenance/docker/c-docs/build/*.svg ../../docs/
	cp ../../maintenance/docker/c-docs/build/*.png ../../docs/

# Emscripten release for the demo build, matching EMSDK_VERSION in the CI workflow
EMSDK_VERSION = 7.0.1

.PHONY: docs-demo
docs-demo:
	(cd ../.. && docker run --rm -v $$(pwd):/src -u $$(id -u):$$(id -g) emscripten/emsdk:$(EMSDK_VERSION) make -C src/c-lib wasm JSONLY=yes)
	mkdir -p ../../docs/demo
	cp ../js-wasm/example.html ../../docs/demo
	cp ../js-wasm/example.mjs ../../docs/demo
	cp ../js-wasm/gs1encoder.mjs ../../docs/demo
	cp ../js-wasm/gs1encoder-wasm.mjs ../../docs/demo

.PHONY: docs-cs
docs-cs:
	../../maintenance/docker/cs-docs/docker-build.sh
	cp ../../docs/cs/GS1.Encoders.html ../../docs/cs/index.html

.PHONY: docs-java
docs-java:
	../../maintenance/docker/java-docs/docker-build.sh
	cat ../../maintenance/docker/java-docs/custom.css >> ../../docs/java/stylesheet.css
	cp ../../maintenance/docker/java-docs/input_output_buffers.svg ../../docs/java/

.PHONY: docs-swift
docs-swift:
	../../maintenance/docker/swift-docs/docker-build.sh
	cp ../../maintenance/docker/swift-docs/input_output_buffers.svg ../../docs/swift/

.PHONY: docs-js-wasm
docs-js-wasm:
	../../maintenance/docker/js-wasm-docs/docker-build.sh
	cp ../../docs/js-wasm/module-gs1encoder.html ../../docs/js-wasm/index.html

.PHONY: docs
docs: docs-clib docs-cs docs-java docs-swift docs-js-wasm docs-demo

.PHONY: copyright
copyright:
	# Vendored Syntax Dictionary files take their years from upstream; symlinks to directories are skipped
	git ls-files -z .. ':(top,exclude)src/c-lib/syntax' ':(top,exclude)*gs1-syntax-dictionary.txt' | \
		xargs -0 sh -c 'for f do test -f "$$f" && printf "%s\0" "$$f"; done' sh | \
		xargs -0 -I{} sed -i --follow-symlinks -e "s/Copyright (c) \([[:digit:]]\{4\}\)\(-[[:digit:]]\{4\}\)\{0,1\} GS1 AISBL/Copyright (c) \1-$$(date +'%Y') GS1 AISBL/" -e "s/Copyright (c) \([[:digit:]]\{4\}\)-\1 GS1 AISBL/Copyright (c) \1 GS1 AISBL/" {}

.PHONY: setversion
setversion:
	sed -i -E \
	    -e 's|^#define GS1_ENCODERS_VERSION_MAJOR[[:space:]]+[[:digit:]]+|#define GS1_ENCODERS_VERSION_MAJOR\t$(MAJOR)|' \
	    -e 's|^#define GS1_ENCODERS_VERSION_MINOR[[:space:]]+[[:digit:]]+|#define GS1_ENCODERS_VERSION_MINOR\t$(MINOR)|' \
	    -e 's|^#define GS1_ENCODERS_VERSION_PATCH[[:space:]]+[[:digit:]]+|#define GS1_ENCODERS_VERSION_PATCH\t$(PATCH)|' \
	    -e 's|^#define GS1_ENCODERS_VERSION[[:space:]]+"[^"]*"|#define GS1_ENCODERS_VERSION\t\t"$(VERSION)"|' \
	    $(NAME).h
	sed -i -E 's|<Version>[^<]*</Version>|<Version>$(VERSION)</Version>|' ../dotnet-lib/gs1encoders-dotnet-lib.csproj ../dotnet-app/gs1encoders-dotnet-app.csproj
	(cd ../js-wasm && npm version --allow-same-version $(VERSION))
	sed -i 's/name="Implementation-Version" value="[[:digit:]]\+\.[[:digit:]]\+\.[[:digit:]]\+"/name="Implementation-Version" value="$(VERSION)"/' ../java/build.xml

.PHONY: superlinter
superlinter:
	docker run --rm \
		-e RUN_LOCAL=true \
		-e VALIDATE_ALL_CODEBASE=true \
		-e DEFAULT_BRANCH=master \
		-e LINTER_RULES_PATH=.github/linters \
		-e 'FILTER_REGEX_EXCLUDE=(src/c-lib/syntax/|src/c-lib/aitable\.|docs/|maintenance/docker/.*/build/|node_modules/|\.gradle/|Pods/|\.build/|src/c-lib/build|src/android/gradlew|corpus-|src/android/app/src/main/cpp/gs1encoders(/|$$)|src/swift/Sources/CGS1Encoders/(c-lib|include)(/|$$))' \
		$(shell grep -v '^\#' ../../.github/linters/superlinter-disabled.env | grep '=' | sed 's/^/-e /') \
		-v `pwd`/../..:/tmp/lint \
		ghcr.io/super-linter/super-linter:v8

.PHONY: syncsyntaxdict
syncsyntaxdict:
	cp ../../../gs1-syntax-dictionary/gs1-syntax-dictionary.txt .
	cp ../../../gs1-syntax-dictionary/src/acutest.h syntax/
	cp ../../../gs1-syntax-dictionary/src/gs1syntaxdictionary.c syntax/
	cp ../../../gs1-syntax-dictionary/src/gs1syntaxdictionary.h syntax/
	cp ../../../gs1-syntax-dictionary/src/gs1syntaxdictionary-test.c syntax/
	cp ../../../gs1-syntax-dictionary/src/gs1syntaxdictionary-utils.h syntax/
	cp ../../../gs1-syntax-dictionary/src/lint_*.c syntax/
	cp ../../../gs1-syntax-dictionary/src/test-gcp-lookup.h syntax/
	cp ../../../gs1-syntax-dictionary/src/unittest.h syntax/
	mv aitable.inc aitable.$$(date +%s)
	cat gs1-syntax-dictionary.txt | ./build-embedded-ai-table.pl > aitable.inc.new && mv aitable.inc.new aitable.inc


-include $(DEPS)
