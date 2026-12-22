/* SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Names for interrupts:
 *
 *   __attribute__((dsp_interrupt(DSP_CPU_MAIL))) void OnMail(void) { ... }
 *
 * The compiler also knows them as text, without this file: dsp_interrupt("cpu_mail"). */

#pragma once

#include "Dsp/Version.h"

typedef enum {
  DSP_STACK_OVERFLOW = 1,         /* or underflow */
  DSP_INTERRUPT_2 = 2,            /* what raises this is not known */
  DSP_ACCELERATOR_READ_END = 3,   /* raw reads reached the end address */
  DSP_ACCELERATOR_WRITE_END = 4,  /* raw writes did */
  DSP_ACCELERATOR_SAMPLE_END = 5, /* reads of samples did */
  DSP_INTERRUPT_6 = 6,            /* nor this */
  DSP_CPU_MAIL = 7,               /* the CPU asked for attention */
} DspInterrupt;

/* The vectors start at address 0 of the program and have room for two words each. The compiler
 * writes them, but programs can put their own there with dsp_code(0). Jumps are followed by the
 * address. */
typedef enum {
  DSP_OPCODE_NOP = 0x0000,
  DSP_OPCODE_HALT = 0x0021,
  DSP_OPCODE_JUMP = 0x029f,
  DSP_OPCODE_RETURN_FROM_INTERRUPT = 0x02ff,
} DspOpcode;
#define DSP_VECTOR_COUNT 8
