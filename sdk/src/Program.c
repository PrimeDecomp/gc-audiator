/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "Dsp/Program.h"

#include "Dsp/Mail.h"
#include "Dsp/Operations.h"
#include "Dsp/Registers.h"
#include "Dsp/Rom.h"

void DspReceiveProgram(DspProgram *program) {
  /* About saving this program's memory, which it does not do. */
  for (uint16_t i = 0; i < 3; ++i) {
    DspReceiveMail();
  }

  program->code = DspReceiveMail() & 0x0fffffff;
  program->codeLength = (uint16_t)DspReceiveMail();
  program->codeAddress = (uint16_t)DspReceiveMail();
  program->entry = (uint16_t)DspReceiveMail();
  program->data = DspReceiveMail() & 0x0fffffff;
  program->dataLength = (uint16_t)DspReceiveMail();
  program->dataAddress = (uint16_t)DspReceiveMail();
}

void DspStartProgram(const DspProgram *program) {
  DspDisableInterrupts();
  DspDisableCpuInterrupt();

  /* Everything is read before the first register is set, because reading uses registers. */
  const DspProgram next = *program;
  const uint16_t codeHigh = (uint16_t)(next.code >> 16);
  const uint16_t dataHigh = (uint16_t)(next.data >> 16);
  rIX0 = codeHigh;
  rIX1 = (uint16_t)next.code;
  rIX2 = next.codeAddress;
  rIX3 = next.codeLength;
  rAX1H = next.dataAddress;
  rAX1L = next.dataLength;
  rAX0L = (uint16_t)next.data;
  rAX0H = dataHigh;
  rAR0 = next.entry;
  DspRomStartProgram();
}
