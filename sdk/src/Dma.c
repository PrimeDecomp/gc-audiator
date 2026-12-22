/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "Dsp/Dma.h"

/* Pointers are byte addresses as integers. */
static uint16_t WordAddress(const void *pointer) {
  return (uint16_t)((int16_t)(intptr_t)pointer >> 1);
}

/* TIMING: measured on a Wii, in DSP cycles, within 3 from 32 to 4096 bytes: 3 + 7.5 for every 32
 * bytes to the DSP, and 9 + 8 from it. Shorter transfers take 8 to 9, and 11 to 14 from the DSP. */
void DspWaitForDma(void) {
  while (gDSCR & DSP_BUSY) {
  }
}

void DspStartDma(DspDmaControl control, uint32_t mainMemory, uint16_t dspAddress, uint16_t length) {
  DspWaitForDma();
  gDSMAH = (uint16_t)(mainMemory >> 16);
  gDSMAL = (uint16_t)mainMemory;
  gDSPA = dspAddress;
  gDSCR = control;
  gDSBL = length;
}

void DspReadMainMemory(void *to, uint32_t from, uint16_t length) {
  DspStartDma(DSP_TO_DATA, from, WordAddress(to), length);
  DspWaitForDma();
}

void DspWriteMainMemory(uint32_t to, const void *from, uint16_t length) {
  DspStartDma(DSP_FROM_DATA, to, WordAddress(from), length);
  DspWaitForDma();
}
