/* SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Mail to and from the CPU. Mails have 31 bits. */

#pragma once

#include "Dsp/Ports.h"

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

static inline bool DspHasMail(void) { return (gCMBH & DSP_MAIL_WAITING) != 0; }
uint32_t DspReceiveMail(void); /* waits for one */

/* Waits until the CPU has read the last mail. */
void DspSendMail(uint32_t mail);
static inline void DspInterruptCpu(void) { gDIRQ = 1; }

#ifdef __cplusplus
}
#endif
