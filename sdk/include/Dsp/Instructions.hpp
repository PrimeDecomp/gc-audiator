// SPDX-License-Identifier: GPL-2.0-or-later
//
// Instructions.h for C++, which describes them:
//
//   op::Clr(op::ACC0, op::Mv(op::AX1L, op::AC1M));
//   if (flags::Zero()) { ... }

#pragma once

#include "Dsp/BindingVersion.hpp"
#include "Dsp/Instructions.h"

#define DSP_OP [[gnu::always_inline]] inline
#define DSP_EXT [[gnu::always_inline]] constexpr SParallel

namespace dsp {
namespace flags {
DSP_OP bool GreaterEqual() { return DspIsGreaterEqual(); }
DSP_OP bool Less() { return DspIsLess(); }
DSP_OP bool Greater() { return DspIsGreater(); }
DSP_OP bool LessEqual() { return DspIsLessEqual(); }
DSP_OP bool NotZero() { return DspIsNotZero(); }
DSP_OP bool Zero() { return DspIsZero(); }
DSP_OP bool NotCarry() { return DspIsNotCarry(); }
DSP_OP bool Carry() { return DspIsCarry(); }
DSP_OP bool NotX8() { return DspIsNotX8(); }
DSP_OP bool X8() { return DspIsX8(); }
DSP_OP bool NotXA() { return DspIsNotXA(); }
DSP_OP bool XA() { return DspIsXA(); }
DSP_OP bool NotLogicZero() { return DspIsNotLogicZero(); }
DSP_OP bool LogicZero() { return DspIsLogicZero(); }
DSP_OP bool Overflow() { return DspIsOverflow(); }
} // namespace flags

namespace op {

using ECondition = DspCondition;
constexpr ECondition GREATER_EQUAL = DSP_GREATER_EQUAL;
constexpr ECondition LESS = DSP_LESS;
constexpr ECondition GREATER = DSP_GREATER;
constexpr ECondition LESS_EQUAL = DSP_LESS_EQUAL;
constexpr ECondition NOT_ZERO = DSP_NOT_ZERO;
constexpr ECondition ZERO = DSP_ZERO;
constexpr ECondition NOT_CARRY = DSP_NOT_CARRY;
constexpr ECondition CARRY = DSP_CARRY;
constexpr ECondition NOT_X8 = DSP_NOT_X8;
constexpr ECondition X8 = DSP_X8;
constexpr ECondition NOT_XA = DSP_NOT_XA;
constexpr ECondition XA = DSP_XA;
constexpr ECondition NOT_LOGIC_ZERO = DSP_NOT_LOGIC_ZERO;
constexpr ECondition LOGIC_ZERO = DSP_LOGIC_ZERO;
constexpr ECondition OVERFLOW = DSP_OVERFLOW;

DSP_OP void Word(uint16_t word) { DspWord(word); }
DSP_OP void Word2(uint16_t word, uint16_t operand) { DspWord2(word, operand); }
DSP_OP void WordAddress(uint16_t word, const volatile void* address) {
  DspWordAddress(word, address);
}

using ERegister = DspRegister;
constexpr ERegister AR0 = DSP_AR0;
constexpr ERegister AR1 = DSP_AR1;
constexpr ERegister AR2 = DSP_AR2;
constexpr ERegister AR3 = DSP_AR3;
constexpr ERegister IX0 = DSP_IX0;
constexpr ERegister IX1 = DSP_IX1;
constexpr ERegister IX2 = DSP_IX2;
constexpr ERegister IX3 = DSP_IX3;
constexpr ERegister WR0 = DSP_WR0;
constexpr ERegister WR1 = DSP_WR1;
constexpr ERegister WR2 = DSP_WR2;
constexpr ERegister WR3 = DSP_WR3;
constexpr ERegister ST0 = DSP_ST0;
constexpr ERegister ST1 = DSP_ST1;
constexpr ERegister ST2 = DSP_ST2;
constexpr ERegister ST3 = DSP_ST3;
constexpr ERegister AC0H = DSP_AC0H;
constexpr ERegister AC1H = DSP_AC1H;
constexpr ERegister CR = DSP_CR;
constexpr ERegister SR = DSP_SR;
constexpr ERegister PRODL = DSP_PRODL;
constexpr ERegister PRODM1 = DSP_PRODM1;
constexpr ERegister PRODH = DSP_PRODH;
constexpr ERegister PRODM2 = DSP_PRODM2;
constexpr ERegister AX0L = DSP_AX0L;
constexpr ERegister AX1L = DSP_AX1L;
constexpr ERegister AX0H = DSP_AX0H;
constexpr ERegister AX1H = DSP_AX1H;
constexpr ERegister AC0L = DSP_AC0L;
constexpr ERegister AC1L = DSP_AC1L;
constexpr ERegister AC0M = DSP_AC0M;
constexpr ERegister AC1M = DSP_AC1M;

using EAccumulator = DspAccumulator;
constexpr EAccumulator ACC0 = DSP_ACC0;
constexpr EAccumulator ACC1 = DSP_ACC1;

using EOperand = DspOperand;
constexpr EOperand AX0 = DSP_AX0;
constexpr EOperand AX1 = DSP_AX1;

// Parallel operations, which the last argument of many instructions can be.
struct SParallel {
  uint16_t mCode = 0;
};
DSP_EXT Dr(ERegister address) { return {uint16_t(DspDr(address))}; }
DSP_EXT Ir(ERegister address) { return {uint16_t(DspIr(address))}; }
DSP_EXT Nr(ERegister address) { return {uint16_t(DspNr(address))}; }
DSP_EXT Mv(ERegister to, ERegister from) { return {uint16_t(DspMv(to, from))}; }
DSP_EXT S(ERegister address, ERegister from) { return {uint16_t(DspS(address, from))}; }
DSP_EXT Sn(ERegister address, ERegister from) { return {uint16_t(DspSn(address, from))}; }
DSP_EXT L(ERegister to, ERegister address) { return {uint16_t(DspL(to, address))}; }
DSP_EXT Ln(ERegister to, ERegister address) { return {uint16_t(DspLn(to, address))}; }
DSP_EXT Ls(ERegister to, EAccumulator from) { return {uint16_t(DspLs(to, from))}; }
DSP_EXT Sl(EAccumulator from, ERegister to) { return {uint16_t(DspSl(from, to))}; }
DSP_EXT Lsn(ERegister to, EAccumulator from) { return {uint16_t(DspLsn(to, from))}; }
DSP_EXT Sln(EAccumulator from, ERegister to) { return {uint16_t(DspSln(from, to))}; }
DSP_EXT Lsm(ERegister to, EAccumulator from) { return {uint16_t(DspLsm(to, from))}; }
DSP_EXT Slm(EAccumulator from, ERegister to) { return {uint16_t(DspSlm(from, to))}; }
DSP_EXT Lsnm(ERegister to, EAccumulator from) { return {uint16_t(DspLsnm(to, from))}; }
DSP_EXT Slnm(EAccumulator from, ERegister to) { return {uint16_t(DspSlnm(from, to))}; }
DSP_EXT Ld(ERegister first, ERegister second, ERegister address) {
  return {uint16_t(DspLd(first, second, address))};
}
DSP_EXT Ldn(ERegister first, ERegister second, ERegister address) {
  return {uint16_t(DspLdn(first, second, address))};
}
DSP_EXT Ldm(ERegister first, ERegister second, ERegister address) {
  return {uint16_t(DspLdm(first, second, address))};
}
DSP_EXT Ldnm(ERegister first, ERegister second, ERegister address) {
  return {uint16_t(DspLdnm(first, second, address))};
}
DSP_EXT Ldax(EOperand to, ERegister address) { return {uint16_t(DspLdax(to, address))}; }
DSP_EXT Ldaxn(EOperand to, ERegister address) { return {uint16_t(DspLdaxn(to, address))}; }
DSP_EXT Ldaxm(EOperand to, ERegister address) { return {uint16_t(DspLdaxm(to, address))}; }
DSP_EXT Ldaxnm(EOperand to, ERegister address) { return {uint16_t(DspLdaxnm(to, address))}; }

DSP_OP void Dar(ERegister address) { DspDar(address); }
DSP_OP void Iar(ERegister address) { DspIar(address); }
DSP_OP void Subarn(ERegister address) { DspSubarn(address); }
DSP_OP void Addarn(ERegister address, ERegister step) { DspAddarn(address, step); }

DSP_OP void Ifcc(ECondition condition) { DspIfcc(condition); }

DSP_OP void Loop(ERegister count) { DspLoop(count); }
DSP_OP void Loopi(uint8_t count) { DspLoopi(count); }
DSP_OP void EndLoop() { DspEndLoop(); }
DSP_OP void BeginLoop(ERegister count) { DspBeginLoop(count); }
DSP_OP void BeginLoopi(uint8_t count) { DspBeginLoopi(count); }

DSP_OP void Lrr(ERegister to, ERegister address) { DspLrr(to, address); }
DSP_OP void Lrrd(ERegister to, ERegister address) { DspLrrd(to, address); }
DSP_OP void Lrri(ERegister to, ERegister address) { DspLrri(to, address); }
DSP_OP void Lrrn(ERegister to, ERegister address) { DspLrrn(to, address); }
DSP_OP void Srr(ERegister address, ERegister from) { DspSrr(address, from); }
DSP_OP void Srrd(ERegister address, ERegister from) { DspSrrd(address, from); }
DSP_OP void Srri(ERegister address, ERegister from) { DspSrri(address, from); }
DSP_OP void Srrn(ERegister address, ERegister from) { DspSrrn(address, from); }
DSP_OP void Ilrr(EAccumulator to, ERegister address) { DspIlrr(to, address); }
DSP_OP void Ilrrd(EAccumulator to, ERegister address) { DspIlrrd(to, address); }
DSP_OP void Ilrri(EAccumulator to, ERegister address) { DspIlrri(to, address); }
DSP_OP void Ilrrn(EAccumulator to, ERegister address) { DspIlrrn(to, address); }

DSP_OP void LriAddress(ERegister to, const volatile void* address) { DspLriAddress(to, address); }
DSP_OP void Jmpr(ERegister address) { DspJmpr(address); }
DSP_OP void Callr(ERegister address) { DspCallr(address); }
[[noreturn]] DSP_OP void Rti() { DspRti(); }

DSP_OP void Addi(EAccumulator to, uint16_t value) { DspAddi(to, value); }
DSP_OP void Xori(EAccumulator to, uint16_t value) { DspXori(to, value); }
DSP_OP void Andi(EAccumulator to, uint16_t value) { DspAndi(to, value); }
DSP_OP void Ori(EAccumulator to, uint16_t value) { DspOri(to, value); }
DSP_OP void Cmpi(EAccumulator to, uint16_t value) { DspCmpi(to, value); }
DSP_OP void Andf(EAccumulator to, uint16_t value) { DspAndf(to, value); }
DSP_OP void Andcf(EAccumulator to, uint16_t value) { DspAndcf(to, value); }
DSP_OP void Addis(EAccumulator to, int8_t value) { DspAddis(to, value); }
DSP_OP void Cmpis(EAccumulator to, int8_t value) { DspCmpis(to, value); }
DSP_OP void Lris(ERegister to, int8_t value) { DspLris(to, value); }

DSP_OP void Lsl(EAccumulator to, uint16_t bits) { DspLsl(to, bits); }
DSP_OP void Lsr(EAccumulator to, uint16_t bits) { DspLsr(to, bits); }
DSP_OP void Asl(EAccumulator to, uint16_t bits) { DspAsl(to, bits); }
DSP_OP void Asr(EAccumulator to, uint16_t bits) { DspAsr(to, bits); }
DSP_OP void Lsrn() { DspLsrn(); }
DSP_OP void Asrn() { DspAsrn(); }
DSP_OP void Lsl16(EAccumulator to, SParallel parallel = {}) { DspLsl16(to, parallel.mCode); }
DSP_OP void Lsr16(EAccumulator to, SParallel parallel = {}) { DspLsr16(to, parallel.mCode); }
DSP_OP void Asr16(EAccumulator to, SParallel parallel = {}) { DspAsr16(to, parallel.mCode); }
DSP_OP void Lsrnrx(EAccumulator to, ERegister bits, SParallel parallel = {}) {
  DspLsrnrx(to, bits, parallel.mCode);
}
DSP_OP void Asrnrx(EAccumulator to, ERegister bits, SParallel parallel = {}) {
  DspAsrnrx(to, bits, parallel.mCode);
}
DSP_OP void Lsrnr(EAccumulator to, SParallel parallel = {}) { DspLsrnr(to, parallel.mCode); }
DSP_OP void Asrnr(EAccumulator to, SParallel parallel = {}) { DspAsrnr(to, parallel.mCode); }

DSP_OP void Xorr(EAccumulator to, ERegister from, SParallel parallel = {}) {
  DspXorr(to, from, parallel.mCode);
}
DSP_OP void Andr(EAccumulator to, ERegister from, SParallel parallel = {}) {
  DspAndr(to, from, parallel.mCode);
}
DSP_OP void Orr(EAccumulator to, ERegister from, SParallel parallel = {}) {
  DspOrr(to, from, parallel.mCode);
}
DSP_OP void Andc(EAccumulator to, SParallel parallel = {}) { DspAndc(to, parallel.mCode); }
DSP_OP void Orc(EAccumulator to, SParallel parallel = {}) { DspOrc(to, parallel.mCode); }
DSP_OP void Xorc(EAccumulator to, SParallel parallel = {}) { DspXorc(to, parallel.mCode); }
DSP_OP void Not(EAccumulator to, SParallel parallel = {}) { DspNot(to, parallel.mCode); }

DSP_OP void Addr(EAccumulator to, ERegister from, SParallel parallel = {}) {
  DspAddr(to, from, parallel.mCode);
}
DSP_OP void Addax(EAccumulator to, EOperand from, SParallel parallel = {}) {
  DspAddax(to, from, parallel.mCode);
}
DSP_OP void Add(EAccumulator to, SParallel parallel = {}) { DspAdd(to, parallel.mCode); }
DSP_OP void Addp(EAccumulator to, SParallel parallel = {}) { DspAddp(to, parallel.mCode); }
DSP_OP void Subr(EAccumulator to, ERegister from, SParallel parallel = {}) {
  DspSubr(to, from, parallel.mCode);
}
DSP_OP void Subax(EAccumulator to, EOperand from, SParallel parallel = {}) {
  DspSubax(to, from, parallel.mCode);
}
DSP_OP void Sub(EAccumulator to, SParallel parallel = {}) { DspSub(to, parallel.mCode); }
DSP_OP void Subp(EAccumulator to, SParallel parallel = {}) { DspSubp(to, parallel.mCode); }
DSP_OP void Movr(EAccumulator to, ERegister from, SParallel parallel = {}) {
  DspMovr(to, from, parallel.mCode);
}
DSP_OP void Movax(EAccumulator to, EOperand from, SParallel parallel = {}) {
  DspMovax(to, from, parallel.mCode);
}
DSP_OP void Mov(EAccumulator to, SParallel parallel = {}) { DspMov(to, parallel.mCode); }
DSP_OP void Movp(EAccumulator to, SParallel parallel = {}) { DspMovp(to, parallel.mCode); }
DSP_OP void Addaxl(EAccumulator to, EOperand from, SParallel parallel = {}) {
  DspAddaxl(to, from, parallel.mCode);
}
DSP_OP void Incm(EAccumulator to, SParallel parallel = {}) { DspIncm(to, parallel.mCode); }
DSP_OP void Inc(EAccumulator to, SParallel parallel = {}) { DspInc(to, parallel.mCode); }
DSP_OP void Decm(EAccumulator to, SParallel parallel = {}) { DspDecm(to, parallel.mCode); }
DSP_OP void Dec(EAccumulator to, SParallel parallel = {}) { DspDec(to, parallel.mCode); }
DSP_OP void Neg(EAccumulator to, SParallel parallel = {}) { DspNeg(to, parallel.mCode); }
DSP_OP void Movnp(EAccumulator to, SParallel parallel = {}) { DspMovnp(to, parallel.mCode); }
DSP_OP void Clr(EAccumulator to, SParallel parallel = {}) { DspClr(to, parallel.mCode); }
DSP_OP void Abs(EAccumulator to, SParallel parallel = {}) { DspAbs(to, parallel.mCode); }
DSP_OP void Clrl(EAccumulator to, SParallel parallel = {}) { DspClrl(to, parallel.mCode); }
DSP_OP void Addpaxz(EAccumulator to, EOperand from, SParallel parallel = {}) {
  DspAddpaxz(to, from, parallel.mCode);
}
DSP_OP void Movpz(EAccumulator to, SParallel parallel = {}) { DspMovpz(to, parallel.mCode); }

DSP_OP void Cmp(SParallel parallel = {}) { DspCmp(parallel.mCode); }
DSP_OP void Tst(EAccumulator value, SParallel parallel = {}) { DspTst(value, parallel.mCode); }
DSP_OP void Tstaxh(ERegister value, SParallel parallel = {}) { DspTstaxh(value, parallel.mCode); }
DSP_OP void Tstprod(SParallel parallel = {}) { DspTstprod(parallel.mCode); }
DSP_OP void Cmpaxh(EAccumulator left, ERegister right, SParallel parallel = {}) {
  DspCmpaxh(left, right, parallel.mCode);
}

DSP_OP void Clrp(SParallel parallel = {}) { DspClrp(parallel.mCode); }
DSP_OP void Nx(SParallel parallel = {}) { DspNx(parallel.mCode); }
DSP_OP void Mulaxh(SParallel parallel = {}) { DspMulaxh(parallel.mCode); }
DSP_OP void Mul(EOperand factors, SParallel parallel = {}) { DspMul(factors, parallel.mCode); }
DSP_OP void Mulmvz(EOperand factors, EAccumulator sum, SParallel parallel = {}) {
  DspMulmvz(factors, sum, parallel.mCode);
}
DSP_OP void Mulac(EOperand factors, EAccumulator sum, SParallel parallel = {}) {
  DspMulac(factors, sum, parallel.mCode);
}
DSP_OP void Mulmv(EOperand factors, EAccumulator sum, SParallel parallel = {}) {
  DspMulmv(factors, sum, parallel.mCode);
}
DSP_OP void Mulx(ERegister left, ERegister right, SParallel parallel = {}) {
  DspMulx(left, right, parallel.mCode);
}
DSP_OP void Mulxmvz(ERegister left, ERegister right, EAccumulator sum, SParallel parallel = {}) {
  DspMulxmvz(left, right, sum, parallel.mCode);
}
DSP_OP void Mulxac(ERegister left, ERegister right, EAccumulator sum, SParallel parallel = {}) {
  DspMulxac(left, right, sum, parallel.mCode);
}
DSP_OP void Mulxmv(ERegister left, ERegister right, EAccumulator sum, SParallel parallel = {}) {
  DspMulxmv(left, right, sum, parallel.mCode);
}
DSP_OP void Mulc(EAccumulator left, ERegister right, SParallel parallel = {}) {
  DspMulc(left, right, parallel.mCode);
}
DSP_OP void Mulcmvz(EAccumulator left, ERegister right, EAccumulator sum, SParallel parallel = {}) {
  DspMulcmvz(left, right, sum, parallel.mCode);
}
DSP_OP void Mulcac(EAccumulator left, ERegister right, EAccumulator sum, SParallel parallel = {}) {
  DspMulcac(left, right, sum, parallel.mCode);
}
DSP_OP void Mulcmv(EAccumulator left, ERegister right, EAccumulator sum, SParallel parallel = {}) {
  DspMulcmv(left, right, sum, parallel.mCode);
}
DSP_OP void Maddx(ERegister left, ERegister right, SParallel parallel = {}) {
  DspMaddx(left, right, parallel.mCode);
}
DSP_OP void Msubx(ERegister left, ERegister right, SParallel parallel = {}) {
  DspMsubx(left, right, parallel.mCode);
}
DSP_OP void Maddc(EAccumulator left, ERegister right, SParallel parallel = {}) {
  DspMaddc(left, right, parallel.mCode);
}
DSP_OP void Msubc(EAccumulator left, ERegister right, SParallel parallel = {}) {
  DspMsubc(left, right, parallel.mCode);
}
DSP_OP void Madd(EOperand factors, SParallel parallel = {}) { DspMadd(factors, parallel.mCode); }
DSP_OP void Msub(EOperand factors, SParallel parallel = {}) { DspMsub(factors, parallel.mCode); }

} // namespace op

DSP_OP void Set16(op::SParallel parallel = {}) { DspSet16(parallel.mCode); }
DSP_OP void Set40(op::SParallel parallel = {}) { DspSet40(parallel.mCode); }
DSP_OP void M2(op::SParallel parallel = {}) { DspM2(parallel.mCode); }
DSP_OP void M0(op::SParallel parallel = {}) { DspM0(parallel.mCode); }
DSP_OP void Clr15(op::SParallel parallel = {}) { DspClr15(parallel.mCode); }
DSP_OP void Set15(op::SParallel parallel = {}) { DspSet15(parallel.mCode); }

DSP_OP void Sbclr(uint8_t bit) { DspSbclr(bit); }
DSP_OP void Sbset(uint8_t bit) { DspSbset(bit); }

DSP_OP void Nop() { DspNop(); }
[[noreturn]] DSP_OP void Halt() { DspHalt(); }

} // namespace dsp

#undef DSP_OP
#undef DSP_EXT
