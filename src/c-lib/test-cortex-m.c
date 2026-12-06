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

// Cores with configurable fault status registers (v7-M and v8-M Mainline)
#if defined(__ARM_ARCH_7M__) || defined(__ARM_ARCH_7EM__) || defined(__ARM_ARCH_8M_MAIN__)
#define HAS_CONFIGURABLE_FAULTS
#endif

static void reset(void) {
#ifdef __ARM_FP
	*(volatile uint32_t *)0xE000ED88 |= UINT32_C(0xF) << 20;	// CPACR: enable the FPU, which is off at reset
#endif
	_start();				// newlib's crt0: initialises the C runtime, then calls main()
}

static void semihost(const uint32_t op, const uint32_t arg) {
	__asm__ volatile ("mov r0, %0\n\tmov r1, %1\n\tbkpt 0xAB" : : "r" (op), "r" (arg) : "r0", "r1", "memory");
}

static void fault_hex(volatile char *p, uint32_t v) {	// Byte stores, which no core faults on
	int i;
	for (i = 7; i >= 0; i--, v >>= 4)
		p[i] = "0123456789abcdef"[v & 0xF];
}

// Report the fault without relying on the C runtime, then stop QEMU with a failure status
__attribute__((used, noreturn))
// cppcheck-suppress unusedFunction ; called from the fault handler's assembly
static void fault_report(const uint32_t *const frame, const uint32_t ipsr) {
	static char msg[] = "\nFAULT: exception xxxxxxxx at pc xxxxxxxx cfsr xxxxxxxx hfsr xxxxxxxx\n";
	fault_hex(msg + 18, ipsr & 0x1FF);
	fault_hex(msg + 33, frame[6]);		// The stacked return address
#ifdef HAS_CONFIGURABLE_FAULTS
	fault_hex(msg + 47, *(volatile uint32_t *)0xE000ED28);
	fault_hex(msg + 61, *(volatile uint32_t *)0xE000ED2C);
#endif
	semihost(0x04, (uint32_t)(uintptr_t)msg);	// SYS_WRITE0
	for (;;)
		semihost(0x18, 0x20023);		// SYS_EXIT with ADP_Stopped_RunTimeErrorUnknown
}

// Pass the exception frame, on the main stack since nothing switches to the process stack
__attribute__((naked))
static void fault(void) {
	__asm__ volatile (
		"mrs r0, msp\n"
		"mrs r1, ipsr\n"
		"ldr r2, =fault_report\n"
		"bx r2\n"
		".ltorg\n"
	);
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
