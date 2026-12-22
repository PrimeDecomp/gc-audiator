// SPDX-License-Identifier: GPL-2.0-or-later
//
// Uses what the SDK's library has. RunSdk plays the CPU's part.

#include <Dsp/Dsp.hpp>
#include <string.h>

struct SBlock {
  uint16_t mWords[8];
};

static SBlock sBlocks[3];

int main() {
  dsp::SendMail(0x1234abcd);
  dsp::InterruptCpu();
  const uint32_t address = dsp::ReceiveMail();
  dsp::ReadMainMemory(&sBlocks[0], address, sizeof(SBlock));
  memcpy(&sBlocks[1], &sBlocks[0], sizeof(SBlock));
  memmove(&sBlocks[0].mWords[2], &sBlocks[0].mWords[0], 12);
  memset(&sBlocks[2], 0x5a, sizeof(SBlock));
  dsp::WriteMainMemory(address + 0x100, sBlocks, sizeof(sBlocks));
  dsp::SendMail(1);
  dsp::SProgram program;
  dsp::ReceiveProgram(program);
  dsp::StartProgram(program);
}
