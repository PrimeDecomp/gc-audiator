/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "Dsp/Dma.h"

/* Pointers are byte addresses as integers. */
static uint16_t WordAddress(const void *pointer) {
  return (uint16_t)((int16_t)(intptr_t)pointer >> 1);
}

/* TIMING: how long a transfer takes has not been measured. MusyX allows 315 instructions for 192
 * bytes. */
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
