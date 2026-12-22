/* SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Giving the DSP to another program, with the loader in the ROM. */

#pragma once

#include "Dsp/Version.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  uint32_t code;        /* in main memory */
  uint16_t codeLength;  /* in bytes */
  uint16_t codeAddress; /* in program memory, in words */
  uint16_t entry;
  uint32_t data;        /* in main memory */
  uint16_t dataLength;  /* 0 for none */
  uint16_t dataAddress; /* in data memory, in words */
} DspProgram;

/* Gets this from the CPU, in the ten mails that Nintendo's programs also expect. */
void DspReceiveProgram(DspProgram* program);
void DspStartProgram(const DspProgram* program) __attribute__((noreturn));

#ifdef __cplusplus
}
#endif
