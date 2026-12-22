/* SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Sdk.cpp in C. */

#include <dsp.h>
#include <string.h>

typedef struct {
  uint16_t words[8];
} Block;

static Block sBlocks[3];

int main(void) {
  DspSendMail(0x1234abcd);
  DspInterruptCpu();
  const uint32_t address = DspReceiveMail();
  DspReadMainMemory(&sBlocks[0], address, sizeof(Block));
  memcpy(&sBlocks[1], &sBlocks[0], sizeof(Block));
  memmove(&sBlocks[0].words[2], &sBlocks[0].words[0], 12);
  memset(&sBlocks[2], 0x5a, sizeof(Block));
  DspWriteMainMemory(address + 0x100, sBlocks, sizeof(sBlocks));
  DspSendMail(1);
  DspProgram program;
  DspReceiveProgram(&program);
  DspStartProgram(&program);
}
