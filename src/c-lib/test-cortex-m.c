/**
 * GS1 Barcode Syntax Engine
 *
 * @author Copyright (c) 2026 GS1 AISBL.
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
 *  Bare-metal startup for running the unit tests on a Cortex-M core under
 *  QEMU's MPS2 boards (make test-cortex-m), with console and file access by
 *  semihosting through newlib's librdimon.
 *
 */

#include <stdint.h>

extern char **environ;			// POSIX has applications declare this themselves
extern void _start(void);
int __real_main(int argc, char *argv[]);
int __wrap_main(int argc, char *argv[]);

// Semihosting provides no environment, so pass on the Syntax Dictionary named at build time
// cppcheck-suppress unusedFunction ; called through the linker's --wrap=main
int __wrap_main(int argc, char *argv[]) {
#ifdef CORTEX_M_SYNDICT_ENV
	static char syndict[] = CORTEX_M_SYNDICT_ENV;
	static char *env[2] = { syndict };	// Terminated by the implicitly null second entry
	environ = env;
#endif
	return __real_main(argc, argv);
}

static void reset(void) {
#ifdef __ARM_FP
	*(volatile uint32_t *)0xE000ED88 |= UINT32_C(0xF) << 20;	// CPACR: enable the FPU, which is off at reset
#endif
	_start();				// newlib's crt0: initialises the C runtime, then calls main()
}

static void fault(void) {
	for (;;)
		;
}

// The core loads its initial stack pointer and reset handler from address 0
__attribute__((section(".vectors"), used))
static void (* const vectors[])(void) = {
	(void (*)(void))(uintptr_t)0x20400000,	// Top of the 4 MB SRAM at 0x20000000 on every MPS2 board
	reset,
	fault,					// NMI
	fault,					// HardFault
	fault,					// MemManage
	fault,					// BusFault
	fault,					// UsageFault
};
