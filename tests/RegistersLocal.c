/* SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Registers.cpp in C, with variables of the functions for registers and ports. */

#include <dsp.h>

__attribute__((dsp_code(0))) const uint16_t kVectors[2] = {0x1234, 0x5678};

void WaitForMail(void);

__attribute__((dsp_entry)) void Start(void) {
  DspSet40();
  rCR = 0xff;

  int32_t mail DSP_REG("ACC1");
  do {
    WaitForMail();
    uint16_t low DSP_REG("IX1") = gCMBL;
  } while (mail != DspMiddle(0xabcd));

  uint16_t mailHigh DSP_REG("AC1.M");
  uint16_t flags DSP_REG("AC0.M") = mailHigh;
  flags = flags | 0x10;
  if (flags & 4) {
    DspRomReset();
  }

  uint16_t answerHigh DSP_PORT("DMBH") = 0x8001;
  uint16_t answerLow DSP_PORT(0xfffd) = flags;
  uint16_t address DSP_REG("AX0.L");
  gDSPA = address;
}

__attribute__((noinline)) void WaitForMail(void) {
  uint16_t mail DSP_REG("AC1.M");
  do {
    mail = gCMBH;
  } while (!(mail & 0x8000));
}
