/* SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Transfers between main memory and the DSP. */

#pragma once

#include "Dsp/Ports.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Waits for the last transfer, then starts one and returns. The address in the DSP is in words, and
 * the length in bytes. */
void DspStartDma(DspDmaControl control, uint32_t mainMemory, uint16_t dspAddress, uint16_t length);
void DspWaitForDma(void);

/* For variables. These wait for the end. */
void DspReadMainMemory(void* to, uint32_t from, uint16_t length);
void DspWriteMainMemory(uint32_t to, const void* from, uint16_t length);

#ifdef __cplusplus
}
#endif
