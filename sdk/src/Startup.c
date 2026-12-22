/* SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Runs before main. Programs with their own entry function do not get this. */

#include "Dsp/Names.h"
#include "Dsp/Operations.h"
#include "Dsp/Registers.h"

#include <stdint.h>

/* From the linker, which puts values in the place of addresses. */
extern char __dsp_data_load[];
extern char __dsp_data_words[];
extern char __dsp_zero_words[];
extern char __dsp_interrupts[];

int main(void);

__attribute__((dsp_entry)) void _start(void) {
  /* What compiled code needs. */
  DspSet16();
  DspKeepProducts();
  DspUnsignedLowHalves();
  rShortAddressPage = DSP_HARDWARE_PAGE;
  rWrap0 = DSP_NO_WRAP;
  rWrap1 = DSP_NO_WRAP;
  rWrap2 = DSP_NO_WRAP;
  rWrap3 = DSP_NO_WRAP;

  /* Initial values. The loops do not run at all if their counts are 0. */
  rAR0 = (uint16_t)(intptr_t)__dsp_data_load;
  rAR1 = 0;
  rAX0L = (uint16_t)(intptr_t)__dsp_data_words;
  DspBeginLoop(DSP_AX0L);
  DspIlrri(DSP_ACC0, DSP_AR0);
  DspSrri(DSP_AR1, DSP_AC0M);
  DspEndLoop();

  /* Variables that start at 0. */
  DspClr(DSP_ACC0);
  rAX0L = (uint16_t)(intptr_t)__dsp_zero_words;
  DspLoop(DSP_AX0L);
  DspSrri(DSP_AR1, DSP_AC0M);

  /* Interrupts, if the program handles any. */
  rAC0M = (uint16_t)(intptr_t)__dsp_interrupts;
  if (rAC0M & 1) {
    DspEnableCpuInterrupt();
  }

  if (rAC0M & 2) {
    DspEnableInterrupts();
  }

  main();
}
