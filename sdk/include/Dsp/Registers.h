/* SPDX-License-Identifier: GPL-2.0-or-later
 *
 * The DSP's own registers as variables.
 *
 * These are for programs with an entry function of their own that control every register, as
 * assembly does. Assignments between them, ports and constants, operations such as rAC0M = rAC0M &
 * 0xfff, and tests of a bit or of a whole accumulator are single instructions. Anything else that a
 * function computes uses the AX and AC registers and changes them. */

#pragma once

#include "Dsp/Version.h"

#include <stdint.h>

/* Lets a variable of a function stand for a register, by its name in the manual:
 *
 *   uint16_t length DSP_REG("AC1.M") = gLength; */
#define DSP_REG(name) __attribute__((dsp_reg(name)))

#ifdef __cplusplus
extern "C" {
#endif

/* Addresses. */
extern volatile uint16_t rAR0 DSP_REG("AR0");
extern volatile uint16_t rAR1 DSP_REG("AR1");
extern volatile uint16_t rAR2 DSP_REG("AR2");
extern volatile uint16_t rAR3 DSP_REG("AR3");

/* Steps for the addresses. */
extern volatile uint16_t rIX0 DSP_REG("IX0");
extern volatile uint16_t rIX1 DSP_REG("IX1");
extern volatile uint16_t rIX2 DSP_REG("IX2");
extern volatile uint16_t rIX3 DSP_REG("IX3");

/* Lengths of circular buffers, less 1; 0xffff for none. */
extern volatile uint16_t rWR0 DSP_REG("WR0");
extern volatile uint16_t rWR1 DSP_REG("WR1");
extern volatile uint16_t rWR2 DSP_REG("WR2");
extern volatile uint16_t rWR3 DSP_REG("WR3");

#define DSP_NO_WRAP 0xffff

/* Parts of the accumulators: H has 8 bits, M and L have 16. */
extern volatile uint16_t rAC0H DSP_REG("AC0.H");
extern volatile uint16_t rAC1H DSP_REG("AC1.H");

/* The page of the short loads and stores that the compiler uses for ports. Has to be 0xff. */
extern volatile uint16_t rCR DSP_REG("CR");
#define DSP_HARDWARE_PAGE 0x00ff

/* Status. */
extern volatile uint16_t rSR DSP_REG("SR");

/* Operands. */
extern volatile uint16_t rAX0L DSP_REG("AX0.L");
extern volatile uint16_t rAX1L DSP_REG("AX1.L");
extern volatile uint16_t rAX0H DSP_REG("AX0.H");
extern volatile uint16_t rAX1H DSP_REG("AX1.H");
extern volatile uint16_t rAC0L DSP_REG("AC0.L");
extern volatile uint16_t rAC1L DSP_REG("AC1.L");
extern volatile uint16_t rAC0M DSP_REG("AC0.M");
extern volatile uint16_t rAC1M DSP_REG("AC1.M");

/* Whole accumulators, without the high 8 bits. Comparing one with DspMiddle(x) for equality is a
 * single instruction, which does look at all 40 bits. */
extern volatile int32_t rACC0 DSP_REG("ACC0");
extern volatile int32_t rACC1 DSP_REG("ACC1");

/* An accumulator's value when its middle part has just been loaded in 40-bit mode. */
#define DspMiddle(value) ((int32_t)((uint32_t)(value) << 16))

/* The product, in the parts that it is kept in. */
extern volatile uint16_t rPRODL DSP_REG("PROD.L");
extern volatile uint16_t rPRODM1 DSP_REG("PROD.M1");
extern volatile uint16_t rPRODH DSP_REG("PROD.H");
extern volatile uint16_t rPRODM2 DSP_REG("PROD.M2");

/* The tops of the stacks: of calls, of $SR, and of the addresses and counts of loops. Reading one
 * takes it off, and writing one puts it on. */
extern volatile uint16_t rST0 DSP_REG("ST0");
extern volatile uint16_t rST1 DSP_REG("ST1");
extern volatile uint16_t rST2 DSP_REG("ST2");
extern volatile uint16_t rST3 DSP_REG("ST3");

#ifdef __cplusplus
}
#endif
