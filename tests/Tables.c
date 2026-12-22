/* SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Functions in tables, jumps to functions instead of calls, and handlers without the compiler's
 * help. Tables.ds is the same program in assembly. */

#include <dsp.h>

#define TAIL __attribute__((musttail)) return

static void Double(void);
static void Stop(void);
static void Loop(void);
static void OnMail(void);

/* As from a header: the section only comes with the definition. */
__attribute__((dsp_code)) extern void (*const kCommands[])(void);

typedef struct {
  uint16_t opcode;
  void (*handler)(void);
} Vector;

__attribute__((dsp_code(0))) static const Vector kVectors[DSP_VECTOR_COUNT] = {
    [DSP_CPU_MAIL] = {DSP_OPCODE_JUMP, OnMail},
};

__attribute__((dsp_entry)) void Start(void) {
  rCR = DSP_HARDWARE_PAGE;
  DspUse16Bits();
  TAIL Loop();
}

/* Comes right after the function that jumps to it, so that the jump is left out. */
__attribute__((noinline)) static void Loop(void) {
  DspLoadAddress(DSP_AR3, kCommands);
  rIX3 = gCMBL;
  DspAddStep(DSP_AR3, DSP_IX3);
  DspLoadProgram(DSP_ACC0, DSP_AR3);
  rAR3 = rAC0M;
  DspJumpTo(DSP_AR3);
  DspHalt();
}

static void Double(void) {
  DspArithmeticShiftLeft(DSP_ACC1, 1);
  DspTest(DSP_ACC1);
  if (DspIsZero()) {
    TAIL Loop();
  }

  DspIncrementMiddle(DSP_ACC1);
  TAIL Loop();
}

__attribute__((dsp_code)) void (*const kCommands[])(void) = {Double, Stop, DspRomReset};

static void Stop(void) {
  gDMBL = rAC1M;
  DspHalt();
}

static void OnMail(void) {
  gDIRQ = 1;
  DspReturnFromInterrupt();
}
