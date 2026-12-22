/* SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Functions in the DSP's program ROM. They take their parameters in registers. The names and uses
 * come from the free replacement ROM in Dolphin. */

#pragma once

#include "Dsp/Version.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Waits for the CPU to send a program, as after a reset. */
void DspRomReset(void) __attribute__((dsp_rom(0x8000), noreturn));
/* Both use $AC0.M. The first leaves the high half of the mail in it. */
void DspRomWaitForCpuMail(void) __attribute__((dsp_rom(0x8078)));
void DspRomWaitForDspMail(void) __attribute__((dsp_rom(0x807e)));
/* Loads a program from main memory at $IX0:$IX1 to $IX2, with $IX3 bytes, and jumps to $AR0. */
void DspRomStartProgram(void) __attribute__((dsp_rom(0x80b5), noreturn));

/* Like DspRomStartProgram, but first moves data between memories: from main memory at $AX0 to data
 * memory at $AX1.H, with $AX1.L bytes. With $IX3 at 0 this is all it does, and the caller goes on.
 */
void DspRomLoadData(void) __attribute__((dsp_loader(0x80bc)));
/* From data memory at $AX1.H to main memory at $AX0, with $AX1.L bytes. */
void DspRomStoreData(void) __attribute__((dsp_rom(0x808b)));

/* These mix 32 samples at $AR0 into 32-bit sums, and are what games' mixers spend their time in. $AR1
 * has the volume and how much it changes with every sample, $AR2 the sums. The last sample, with its
 * volume, is in $AX0.L afterwards. Two does the same again for a second channel: samples at $IX0,
 * sums at $IX1, volume after the first one, and the last sample in $AX1.H. */

/* With a constant volume. $AR3 is where the new sums go: usually $AR2. */
void DspRomMix(void) __attribute__((dsp_rom(0x81f9)));
void DspRomMixTwo(void) __attribute__((dsp_rom(0x80e7)));

/* With a changing volume, which is stored back. $AR3 has room for 32 words, or 64 for two. */
void DspRomMixRamp(void) __attribute__((dsp_rom(0x845d)));
void DspRomMixTwoRamp(void) __attribute__((dsp_rom(0x8282)));

#ifdef __cplusplus
}
#endif
