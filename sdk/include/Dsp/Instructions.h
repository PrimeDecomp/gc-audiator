/* SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Every instruction, for programs that control every register.
 *
 * Instructions are macros and need constant operands. The last argument of many can be a parallel
 * operation: DspClr(DSP_ACC0, DspMv(DSP_AX1L, DSP_AC1M)).
 *
 * The names are the mnemonics of the manual. Operations.h has readable ones. */

#pragma once

#include "Dsp/Version.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Whether a condition holds after the last instruction that set it, for use in if. */
bool DspIsGreaterEqual(void) __attribute__((dsp_condition(0)));
bool DspIsLess(void) __attribute__((dsp_condition(1)));
bool DspIsGreater(void) __attribute__((dsp_condition(2)));
bool DspIsLessEqual(void) __attribute__((dsp_condition(3)));
bool DspIsNotZero(void) __attribute__((dsp_condition(4)));
bool DspIsZero(void) __attribute__((dsp_condition(5)));
bool DspIsNotCarry(void) __attribute__((dsp_condition(6)));
bool DspIsCarry(void) __attribute__((dsp_condition(7)));
bool DspIsNotX8(void) __attribute__((dsp_condition(8)));
bool DspIsX8(void) __attribute__((dsp_condition(9)));
bool DspIsNotXA(void) __attribute__((dsp_condition(10)));
bool DspIsXA(void) __attribute__((dsp_condition(11)));
bool DspIsNotLogicZero(void) __attribute__((dsp_condition(12)));
bool DspIsLogicZero(void) __attribute__((dsp_condition(13)));
bool DspIsOverflow(void) __attribute__((dsp_condition(14)));

/* The same conditions, for DspIfcc. */
typedef enum {
  DSP_GREATER_EQUAL,
  DSP_LESS,
  DSP_GREATER,
  DSP_LESS_EQUAL,
  DSP_NOT_ZERO,
  DSP_ZERO,
  DSP_NOT_CARRY,
  DSP_CARRY,
  DSP_NOT_X8,
  DSP_X8,
  DSP_NOT_XA,
  DSP_XA,
  DSP_NOT_LOGIC_ZERO,
  DSP_LOGIC_ZERO,
  DSP_OVERFLOW,
} DspCondition;

/* The next instruction only happens if the condition holds. */
#define DspIfcc(condition) DspWord(0x0270 | (condition))

/* Any instruction at all. */
void DspWord(uint16_t word) __attribute__((dsp_word));
void DspWord2(uint16_t word, uint16_t operand) __attribute__((dsp_word));
void DspWordAddress(uint16_t word, const volatile void* address) __attribute__((dsp_word));

/* Registers, as operands. */
typedef enum {
  DSP_AR0,
  DSP_AR1,
  DSP_AR2,
  DSP_AR3,
  DSP_IX0,
  DSP_IX1,
  DSP_IX2,
  DSP_IX3,
  DSP_WR0,
  DSP_WR1,
  DSP_WR2,
  DSP_WR3,
  DSP_ST0,
  DSP_ST1,
  DSP_ST2,
  DSP_ST3,
  DSP_AC0H,
  DSP_AC1H,
  DSP_CR,
  DSP_SR,
  DSP_PRODL,
  DSP_PRODM1,
  DSP_PRODH,
  DSP_PRODM2,
  DSP_AX0L,
  DSP_AX1L,
  DSP_AX0H,
  DSP_AX1H,
  DSP_AC0L,
  DSP_AC1L,
  DSP_AC0M,
  DSP_AC1M,
} DspRegister;

/* Accumulators, also for instructions that change or use only part of one. */
typedef enum {
  DSP_ACC0,
  DSP_ACC1,
} DspAccumulator;

/* Pairs of registers with 32 bits. */
typedef enum {
  DSP_AX0,
  DSP_AX1,
} DspOperand;

/* Parallel operations, which happen at the same time as the instruction. */
#define DspDr(address) (0x04 | (address))
#define DspIr(address) (0x08 | (address))
#define DspNr(address) (0x0c | (address))
#define DspMv(to, from) (0x10 | ((to) & 3) << 2 | ((from) & 3))
#define DspS(address, from) (0x20 | ((from) & 3) << 3 | (address))
#define DspSn(address, from) (0x24 | ((from) & 3) << 3 | (address))
#define DspL(to, address) (0x40 | ((to) & 7) << 3 | (address))
#define DspLn(to, address) (0x44 | ((to) & 7) << 3 | (address))

/* Load through $AR0 and store through $AR3, or the other way around. N adds $IX0 or $IX3, M both.
 */
#define DspLs(to, from) (0x80 | ((to) & 3) << 4 | (from))
#define DspSl(from, to) (0x82 | ((to) & 3) << 4 | (from))
#define DspLsn(to, from) (0x84 | ((to) & 3) << 4 | (from))
#define DspSln(from, to) (0x86 | ((to) & 3) << 4 | (from))
#define DspLsm(to, from) (0x88 | ((to) & 3) << 4 | (from))
#define DspSlm(from, to) (0x8a | ((to) & 3) << 4 | (from))
#define DspLsnm(to, from) (0x8c | ((to) & 3) << 4 | (from))
#define DspSlnm(from, to) (0x8e | ((to) & 3) << 4 | (from))

/* Two loads: the first through $AR0 to $AR2, the second through $AR3. */
#define DspLd(first, second, address)                                                              \
  (0xc0 | ((first) == DSP_AX0H) << 5 | ((second) == DSP_AX1H) << 4 | (address))
#define DspLdn(first, second, address)                                                             \
  (0xc4 | ((first) == DSP_AX0H) << 5 | ((second) == DSP_AX1H) << 4 | (address))
#define DspLdm(first, second, address)                                                             \
  (0xc8 | ((first) == DSP_AX0H) << 5 | ((second) == DSP_AX1H) << 4 | (address))
#define DspLdnm(first, second, address)                                                            \
  (0xcc | ((first) == DSP_AX0H) << 5 | ((second) == DSP_AX1H) << 4 | (address))
#define DspLdax(to, address) (0xc3 | ((address) & 1) << 5 | (to) << 4)
#define DspLdaxn(to, address) (0xc7 | ((address) & 1) << 5 | (to) << 4)
#define DspLdaxm(to, address) (0xcb | ((address) & 1) << 5 | (to) << 4)
#define DspLdaxnm(to, address) (0xcf | ((address) & 1) << 5 | (to) << 4)

/* Address registers. */
#define DspDar(address) DspWord(0x0004 | (address))
#define DspIar(address) DspWord(0x0008 | (address))
#define DspSubarn(address) DspWord(0x000c | (address))
#define DspAddarn(address, step) DspWord(0x0010 | ((step) & 3) << 2 | (address))

/* Loops of a single instruction, the next one, and of all those up to DspEndLoop. No branch may
 * leave or enter the latter. The count is in a register or up to 255, and 0 skips the loop. */
#define DspLoop(count) DspWord(0x0040 | (count))
#define DspLoopi(count) DspWord(0x1000 | (count))
void DspBeginLoopWord(uint16_t word) __attribute__((dsp_loop));
void DspEndLoop(void) __attribute__((dsp_end_loop));
#define DspBeginLoop(count) DspBeginLoopWord(0x0060 | (count))
#define DspBeginLoopi(count) DspBeginLoopWord(0x1100 | (count))

/* Memory at an address register, which then stays, or changes by -1, by 1, or by its step. */
#define DspLrr(to, address) DspWord(0x1800 | (address) << 5 | (to))
#define DspLrrd(to, address) DspWord(0x1880 | (address) << 5 | (to))
#define DspLrri(to, address) DspWord(0x1900 | (address) << 5 | (to))
#define DspLrrn(to, address) DspWord(0x1980 | (address) << 5 | (to))
#define DspSrr(address, from) DspWord(0x1a00 | (address) << 5 | (from))
#define DspSrrd(address, from) DspWord(0x1a80 | (address) << 5 | (from))
#define DspSrri(address, from) DspWord(0x1b00 | (address) << 5 | (from))
#define DspSrrn(address, from) DspWord(0x1b80 | (address) << 5 | (from))

/* The same for program memory, into the middle of an accumulator. */
#define DspIlrr(to, address) DspWord(0x0210 | (to) << 8 | (address))
#define DspIlrrd(to, address) DspWord(0x0214 | (to) << 8 | (address))
#define DspIlrri(to, address) DspWord(0x0218 | (to) << 8 | (address))
#define DspIlrrn(to, address) DspWord(0x021c | (to) << 8 | (address))

/* The address of a variable, function or table, in words. */
#define DspLriAddress(to, address) DspWordAddress(0x0080 | (to), (address))

/* Jumps and calls to what an address register has, such as a function from a table that has the
 * attribute dsp_code. Nothing is known about which registers the function changes. */
#define DspJmpr(address) DspWord(0x170f | (address) << 5)
#define DspCallr(address) DspWord(0x171f | (address) << 5)

/* Ends interrupt handlers that programs put into the vectors by themselves. */
void DspRti(void) __attribute__((dsp_instruction(0x02ff), noreturn));

/* Immediate operands. The short ones have 8 bits, which are extended. */
#define DspAddi(to, value) DspWord2(0x0200 | (to) << 8, (value))
#define DspXori(to, value) DspWord2(0x0220 | (to) << 8, (value))
#define DspAndi(to, value) DspWord2(0x0240 | (to) << 8, (value))
#define DspOri(to, value) DspWord2(0x0260 | (to) << 8, (value))
#define DspCmpi(to, value) DspWord2(0x0280 | (to) << 8, (value))
#define DspAndf(to, value) DspWord2(0x02a0 | (to) << 8, (value))
#define DspAndcf(to, value) DspWord2(0x02c0 | (to) << 8, (value))
#define DspAddis(to, value) DspWord(0x0400 | (to) << 8 | (uint8_t)(value))
#define DspCmpis(to, value) DspWord(0x0600 | (to) << 8 | (uint8_t)(value))
#define DspLris(to, value) DspWord(0x0800 | ((to) & 7) << 8 | (uint8_t)(value))

/* Shifts by constants, and by what a register holds. */
#define DspLsl(to, bits) DspWord(0x1400 | (to) << 8 | ((bits) & 0x3f))
#define DspLsr(to, bits) DspWord(0x1440 | (to) << 8 | ((64 - (bits)) & 0x3f))
#define DspAsl(to, bits) DspWord(0x1480 | (to) << 8 | ((bits) & 0x3f))
#define DspAsr(to, bits) DspWord(0x14c0 | (to) << 8 | ((64 - (bits)) & 0x3f))
#define DspLsrn() DspWord(0x02ca)
#define DspAsrn() DspWord(0x02cb)
#define DspLsl16(to, ...) DspWord(0xf000 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspLsr16(to, ...) DspWord(0xf400 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspAsr16(to, ...) DspWord(0x9100 | (to) << 11 | (__VA_ARGS__ + 0))
#define DspLsrnrx(to, bits, ...) DspWord(0x3480 | ((bits) & 1) << 9 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspAsrnrx(to, bits, ...) DspWord(0x3880 | ((bits) & 1) << 9 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspLsrnr(to, ...) DspWord(0x3c80 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspAsrnr(to, ...) DspWord(0x3e80 | (to) << 8 | (__VA_ARGS__ + 0))

/* Logic, on the middle of an accumulator. C is for the other accumulator. The parallel operation is
 * limited to codes below 0x80. */
#define DspXorr(to, from, ...) DspWord(0x3000 | ((from) & 1) << 9 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspAndr(to, from, ...) DspWord(0x3400 | ((from) & 1) << 9 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspOrr(to, from, ...) DspWord(0x3800 | ((from) & 1) << 9 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspAndc(to, ...) DspWord(0x3c00 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspOrc(to, ...) DspWord(0x3e00 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspXorc(to, ...) DspWord(0x3080 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspNot(to, ...) DspWord(0x3280 | (to) << 8 | (__VA_ARGS__ + 0))

/* Arithmetic. R is for $AX0.L to $AX1.H, Ax for 32 bits, P for the product, and none for the other
 * accumulator. */
#define DspAddr(to, from, ...) DspWord(0x4000 | ((from) & 3) << 9 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspAddax(to, from, ...) DspWord(0x4800 | (from) << 9 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspAdd(to, ...) DspWord(0x4c00 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspAddp(to, ...) DspWord(0x4e00 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspSubr(to, from, ...) DspWord(0x5000 | ((from) & 3) << 9 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspSubax(to, from, ...) DspWord(0x5800 | (from) << 9 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspSub(to, ...) DspWord(0x5c00 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspSubp(to, ...) DspWord(0x5e00 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspMovr(to, from, ...) DspWord(0x6000 | ((from) & 3) << 9 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspMovax(to, from, ...) DspWord(0x6800 | (from) << 9 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspMov(to, ...) DspWord(0x6c00 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspMovp(to, ...) DspWord(0x6e00 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspAddaxl(to, from, ...) DspWord(0x7000 | (from) << 9 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspIncm(to, ...) DspWord(0x7400 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspInc(to, ...) DspWord(0x7600 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspDecm(to, ...) DspWord(0x7800 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspDec(to, ...) DspWord(0x7a00 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspNeg(to, ...) DspWord(0x7c00 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspMovnp(to, ...) DspWord(0x7e00 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspClr(to, ...) DspWord(0x8100 | (to) << 11 | (__VA_ARGS__ + 0))
#define DspAbs(to, ...) DspWord(0xa100 | (to) << 11 | (__VA_ARGS__ + 0))
#define DspClrl(to, ...) DspWord(0xfc00 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspAddpaxz(to, from, ...) DspWord(0xf800 | (from) << 9 | (to) << 8 | (__VA_ARGS__ + 0))
#define DspMovpz(to, ...) DspWord(0xfe00 | (to) << 8 | (__VA_ARGS__ + 0))

/* Tests. */
#define DspCmp(...) DspWord(0x8200 | (__VA_ARGS__ + 0))
#define DspTst(value, ...) DspWord(0xb100 | (value) << 11 | (__VA_ARGS__ + 0))
#define DspTstaxh(value, ...) DspWord(0x8600 | ((value) & 1) << 8 | (__VA_ARGS__ + 0))
#define DspTstprod(...) DspWord(0x8500 | (__VA_ARGS__ + 0))
#define DspCmpaxh(left, right, ...)                                                                \
  DspWord(0xc100 | (left) << 11 | ((right) & 1) << 12 | (__VA_ARGS__ + 0))

/* Products. Mvz, Ac and Mv first move or add the last product to an accumulator. */
#define DspClrp(...) DspWord(0x8400 | (__VA_ARGS__ + 0))
#define DspNx(...) DspWord(0x8000 | (__VA_ARGS__ + 0))
#define DspMulaxh(...) DspWord(0x8300 | (__VA_ARGS__ + 0))
#define DspMul(factors, ...) DspWord(0x9000 | (factors) << 11 | (__VA_ARGS__ + 0))
#define DspMulmvz(factors, sum, ...)                                                               \
  DspWord(0x9200 | (factors) << 11 | (sum) << 8 | (__VA_ARGS__ + 0))
#define DspMulac(factors, sum, ...)                                                                \
  DspWord(0x9400 | (factors) << 11 | (sum) << 8 | (__VA_ARGS__ + 0))
#define DspMulmv(factors, sum, ...)                                                                \
  DspWord(0x9600 | (factors) << 11 | (sum) << 8 | (__VA_ARGS__ + 0))
#define DspMulx(left, right, ...)                                                                  \
  DspWord(0xa000 | ((left) == DSP_AX0H) << 12 | ((right) == DSP_AX1H) << 11 | (__VA_ARGS__ + 0))
#define DspMulxmvz(left, right, sum, ...)                                                          \
  DspWord(0xa200 | ((left) == DSP_AX0H) << 12 | ((right) == DSP_AX1H) << 11 | (sum) << 8 |         \
          (__VA_ARGS__ + 0))
#define DspMulxac(left, right, sum, ...)                                                           \
  DspWord(0xa400 | ((left) == DSP_AX0H) << 12 | ((right) == DSP_AX1H) << 11 | (sum) << 8 |         \
          (__VA_ARGS__ + 0))
#define DspMulxmv(left, right, sum, ...)                                                           \
  DspWord(0xa600 | ((left) == DSP_AX0H) << 12 | ((right) == DSP_AX1H) << 11 | (sum) << 8 |         \
          (__VA_ARGS__ + 0))
#define DspMulc(left, right, ...)                                                                  \
  DspWord(0xc000 | (left) << 12 | ((right) & 1) << 11 | (__VA_ARGS__ + 0))
#define DspMulcmvz(left, right, sum, ...)                                                          \
  DspWord(0xc200 | (left) << 12 | ((right) & 1) << 11 | (sum) << 8 | (__VA_ARGS__ + 0))
#define DspMulcac(left, right, sum, ...)                                                           \
  DspWord(0xc400 | (left) << 12 | ((right) & 1) << 11 | (sum) << 8 | (__VA_ARGS__ + 0))
#define DspMulcmv(left, right, sum, ...)                                                           \
  DspWord(0xc600 | (left) << 12 | ((right) & 1) << 11 | (sum) << 8 | (__VA_ARGS__ + 0))
#define DspMaddx(left, right, ...)                                                                 \
  DspWord(0xe000 | ((left) == DSP_AX0H) << 9 | ((right) == DSP_AX1H) << 8 | (__VA_ARGS__ + 0))
#define DspMsubx(left, right, ...)                                                                 \
  DspWord(0xe400 | ((left) == DSP_AX0H) << 9 | ((right) == DSP_AX1H) << 8 | (__VA_ARGS__ + 0))
#define DspMaddc(left, right, ...)                                                                 \
  DspWord(0xe800 | (left) << 9 | ((right) == DSP_AX1H) << 8 | (__VA_ARGS__ + 0))
#define DspMsubc(left, right, ...)                                                                 \
  DspWord(0xec00 | (left) << 9 | ((right) == DSP_AX1H) << 8 | (__VA_ARGS__ + 0))
#define DspMadd(factors, ...) DspWord(0xf200 | (factors) << 8 | (__VA_ARGS__ + 0))
#define DspMsub(factors, ...) DspWord(0xf600 | (factors) << 8 | (__VA_ARGS__ + 0))

/* The compiler needs 16-bit mode, products that are not doubled and unsigned low halves everywhere
 * but in programs that only do what Registers.h describes. */
#define DspSet16(...) DspWord(0x8e00 | (__VA_ARGS__ + 0))
/* Set40: loading AC.M sets all of the accumulator. */
#define DspSet40(...) DspWord(0x8f00 | (__VA_ARGS__ + 0))
#define DspM2(...) DspWord(0x8a00 | (__VA_ARGS__ + 0))
#define DspM0(...) DspWord(0x8b00 | (__VA_ARGS__ + 0))
#define DspClr15(...) DspWord(0x8c00 | (__VA_ARGS__ + 0))
#define DspSet15(...) DspWord(0x8d00 | (__VA_ARGS__ + 0))

/* Bits 6 to 13 of $SR, which count from 0 here. Operations.h has names for those that are known. */
#define DspSbclr(bit) DspWord(0x1200 | (bit))
#define DspSbset(bit) DspWord(0x1300 | (bit))

void DspNop(void) __attribute__((dsp_instruction(0x0000)));
void DspHalt(void) __attribute__((dsp_instruction(0x0021), noreturn));

#ifdef __cplusplus
}
#endif
