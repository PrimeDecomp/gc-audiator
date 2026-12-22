/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "Dsp/Mail.h"

uint32_t DspReceiveMail(void) {
  uint16_t high = 0;
  do {
    high = gCMBH;
  } while (!(high & DSP_MAIL_WAITING));

  return (uint32_t)(high & 0x7fff) << 16 | gCMBL;
}

void DspSendMail(uint32_t mail) {
  while (gDMBH & DSP_MAIL_WAITING) {
  }

  gDMBH = (uint16_t)(mail >> 16);
  gDMBL = (uint16_t)mail;
}
