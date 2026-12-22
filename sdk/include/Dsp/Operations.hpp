// SPDX-License-Identifier: GPL-2.0-or-later
//
// Operations.h for C++, which describes them:
//
//   op::LoadAddress(op::AR3, kCommands);
//   op::Clear(op::ACC0, op::WithMove(op::AX1L, op::AC1M));

#pragma once

#include "Dsp/BindingVersion.hpp"
#include "Dsp/Instructions.hpp"
#include "Dsp/Operations.h"

#define DSP_OP [[gnu::always_inline]] inline
#define DSP_EXT [[gnu::always_inline]] constexpr SParallel

namespace dsp {
namespace op {

DSP_EXT WithDecrement(ERegister address) { return Dr(address); }
DSP_EXT WithIncrement(ERegister address) { return Ir(address); }
DSP_EXT WithStep(ERegister address) { return Nr(address); }
DSP_EXT WithMove(ERegister to, ERegister from) { return Mv(to, from); }
DSP_EXT WithStore(ERegister address, ERegister from) { return S(address, from); }
DSP_EXT WithStoreStep(ERegister address, ERegister from) { return Sn(address, from); }
DSP_EXT WithLoad(ERegister to, ERegister address) { return L(to, address); }
DSP_EXT WithLoadStep(ERegister to, ERegister address) { return Ln(to, address); }

DSP_EXT WithLoadStore(ERegister to, EAccumulator from) { return Ls(to, from); }
DSP_EXT WithLoadStoreStepFirst(ERegister to, EAccumulator from) { return Lsn(to, from); }
DSP_EXT WithLoadStoreStepSecond(ERegister to, EAccumulator from) { return Lsm(to, from); }
DSP_EXT WithLoadStoreStepBoth(ERegister to, EAccumulator from) { return Lsnm(to, from); }
DSP_EXT WithStoreLoad(EAccumulator from, ERegister to) { return Sl(from, to); }
DSP_EXT WithStoreLoadStepFirst(EAccumulator from, ERegister to) { return Sln(from, to); }
DSP_EXT WithStoreLoadStepSecond(EAccumulator from, ERegister to) { return Slm(from, to); }
DSP_EXT WithStoreLoadStepBoth(EAccumulator from, ERegister to) { return Slnm(from, to); }
DSP_EXT WithLoads(ERegister first, ERegister second, ERegister address) {
  return Ld(first, second, address);
}
DSP_EXT WithLoadsStepFirst(ERegister first, ERegister second, ERegister address) {
  return Ldn(first, second, address);
}
DSP_EXT WithLoadsStepSecond(ERegister first, ERegister second, ERegister address) {
  return Ldm(first, second, address);
}
DSP_EXT WithLoadsStepBoth(ERegister first, ERegister second, ERegister address) {
  return Ldnm(first, second, address);
}
DSP_EXT WithLoadPair(EOperand to, ERegister address) { return Ldax(to, address); }
DSP_EXT WithLoadPairStepFirst(EOperand to, ERegister address) { return Ldaxn(to, address); }
DSP_EXT WithLoadPairStepSecond(EOperand to, ERegister address) { return Ldaxm(to, address); }
DSP_EXT WithLoadPairStepBoth(EOperand to, ERegister address) { return Ldaxnm(to, address); }

DSP_OP void DecrementAddress(ERegister address) { Dar(address); }
DSP_OP void IncrementAddress(ERegister address) { Iar(address); }
DSP_OP void SubtractStep(ERegister address) { Subarn(address); }
DSP_OP void AddStep(ERegister address, ERegister step) { Addarn(address, step); }

DSP_OP void RepeatNext(ERegister count) { Loop(count); }
DSP_OP void RepeatNextTimes(uint8_t count) { Loopi(count); }
DSP_OP void BeginLoopTimes(uint8_t count) { BeginLoopi(count); }
DSP_OP void OnlyIf(ECondition condition) { Ifcc(condition); }

DSP_OP void Load(ERegister to, ERegister address) { Lrr(to, address); }
DSP_OP void LoadDecrement(ERegister to, ERegister address) { Lrrd(to, address); }
DSP_OP void LoadIncrement(ERegister to, ERegister address) { Lrri(to, address); }
DSP_OP void LoadStep(ERegister to, ERegister address) { Lrrn(to, address); }
DSP_OP void Store(ERegister address, ERegister from) { Srr(address, from); }
DSP_OP void StoreDecrement(ERegister address, ERegister from) { Srrd(address, from); }
DSP_OP void StoreIncrement(ERegister address, ERegister from) { Srri(address, from); }
DSP_OP void StoreStep(ERegister address, ERegister from) { Srrn(address, from); }

DSP_OP void LoadProgram(EAccumulator to, ERegister address) { Ilrr(to, address); }
DSP_OP void LoadProgramDecrement(EAccumulator to, ERegister address) { Ilrrd(to, address); }
DSP_OP void LoadProgramIncrement(EAccumulator to, ERegister address) { Ilrri(to, address); }
DSP_OP void LoadProgramStep(EAccumulator to, ERegister address) { Ilrrn(to, address); }

DSP_OP void LoadAddress(ERegister to, const volatile void* address) { LriAddress(to, address); }
DSP_OP void JumpTo(ERegister address) { Jmpr(address); }
DSP_OP void CallAt(ERegister address) { Callr(address); }

DSP_OP void AddConstant(EAccumulator to, uint16_t value) { Addi(to, value); }
DSP_OP void XorConstant(EAccumulator to, uint16_t value) { Xori(to, value); }
DSP_OP void AndConstant(EAccumulator to, uint16_t value) { Andi(to, value); }
DSP_OP void OrConstant(EAccumulator to, uint16_t value) { Ori(to, value); }
DSP_OP void CompareConstant(EAccumulator to, uint16_t value) { Cmpi(to, value); }
DSP_OP void TestAllClear(EAccumulator to, uint16_t value) { Andf(to, value); }
DSP_OP void TestAllSet(EAccumulator to, uint16_t value) { Andcf(to, value); }
DSP_OP void AddShortConstant(EAccumulator to, int8_t value) { Addis(to, value); }
DSP_OP void CompareShortConstant(EAccumulator to, int8_t value) { Cmpis(to, value); }
DSP_OP void LoadShortConstant(ERegister to, int8_t value) { Lris(to, value); }

DSP_OP void ShiftLeft(EAccumulator to, uint16_t bits) { Lsl(to, bits); }
DSP_OP void ShiftRight(EAccumulator to, uint16_t bits) { Lsr(to, bits); }
DSP_OP void ArithmeticShiftLeft(EAccumulator to, uint16_t bits) { Asl(to, bits); }
DSP_OP void ArithmeticShiftRight(EAccumulator to, uint16_t bits) { Asr(to, bits); }
DSP_OP void ShiftLeft16(EAccumulator to, SParallel parallel = {}) { Lsl16(to, parallel); }
DSP_OP void ShiftRight16(EAccumulator to, SParallel parallel = {}) { Lsr16(to, parallel); }
DSP_OP void ArithmeticShiftRight16(EAccumulator to, SParallel parallel = {}) {
  Asr16(to, parallel);
}
DSP_OP void ShiftFirstByOther() { Lsrn(); }
DSP_OP void ArithmeticShiftFirstByOther() { Asrn(); }
DSP_OP void ShiftRightBy(EAccumulator to, ERegister bits, SParallel parallel = {}) {
  Lsrnrx(to, bits, parallel);
}
DSP_OP void ArithmeticShiftRightBy(EAccumulator to, ERegister bits, SParallel parallel = {}) {
  Asrnrx(to, bits, parallel);
}
DSP_OP void ShiftRightByOther(EAccumulator to, SParallel parallel = {}) { Lsrnr(to, parallel); }
DSP_OP void ArithmeticShiftRightByOther(EAccumulator to, SParallel parallel = {}) {
  Asrnr(to, parallel);
}

DSP_OP void XorRegister(EAccumulator to, ERegister from, SParallel parallel = {}) {
  Xorr(to, from, parallel);
}
DSP_OP void AndRegister(EAccumulator to, ERegister from, SParallel parallel = {}) {
  Andr(to, from, parallel);
}
DSP_OP void OrRegister(EAccumulator to, ERegister from, SParallel parallel = {}) {
  Orr(to, from, parallel);
}
DSP_OP void XorOther(EAccumulator to, SParallel parallel = {}) { Xorc(to, parallel); }
DSP_OP void AndOther(EAccumulator to, SParallel parallel = {}) { Andc(to, parallel); }
DSP_OP void OrOther(EAccumulator to, SParallel parallel = {}) { Orc(to, parallel); }
DSP_OP void Invert(EAccumulator to, SParallel parallel = {}) { Not(to, parallel); }

DSP_OP void AddRegister(EAccumulator to, ERegister from, SParallel parallel = {}) {
  Addr(to, from, parallel);
}
DSP_OP void AddPair(EAccumulator to, EOperand from, SParallel parallel = {}) {
  Addax(to, from, parallel);
}
DSP_OP void AddPairLow(EAccumulator to, EOperand from, SParallel parallel = {}) {
  Addaxl(to, from, parallel);
}
DSP_OP void AddOther(EAccumulator to, SParallel parallel = {}) { Add(to, parallel); }
DSP_OP void AddProduct(EAccumulator to, SParallel parallel = {}) { Addp(to, parallel); }
DSP_OP void AddPairToProductRounded(EAccumulator to, EOperand from, SParallel parallel = {}) {
  Addpaxz(to, from, parallel);
}
DSP_OP void SubtractRegister(EAccumulator to, ERegister from, SParallel parallel = {}) {
  Subr(to, from, parallel);
}
DSP_OP void SubtractPair(EAccumulator to, EOperand from, SParallel parallel = {}) {
  Subax(to, from, parallel);
}
DSP_OP void SubtractOther(EAccumulator to, SParallel parallel = {}) { Sub(to, parallel); }
DSP_OP void SubtractProduct(EAccumulator to, SParallel parallel = {}) { Subp(to, parallel); }
DSP_OP void MoveRegister(EAccumulator to, ERegister from, SParallel parallel = {}) {
  Movr(to, from, parallel);
}
DSP_OP void MovePair(EAccumulator to, EOperand from, SParallel parallel = {}) {
  Movax(to, from, parallel);
}
DSP_OP void MoveOther(EAccumulator to, SParallel parallel = {}) { Mov(to, parallel); }
DSP_OP void MoveProduct(EAccumulator to, SParallel parallel = {}) { Movp(to, parallel); }
DSP_OP void MoveProductRounded(EAccumulator to, SParallel parallel = {}) { Movpz(to, parallel); }
DSP_OP void MoveNegatedProduct(EAccumulator to, SParallel parallel = {}) { Movnp(to, parallel); }
DSP_OP void Increment(EAccumulator to, SParallel parallel = {}) { Inc(to, parallel); }
DSP_OP void IncrementMiddle(EAccumulator to, SParallel parallel = {}) { Incm(to, parallel); }
DSP_OP void Decrement(EAccumulator to, SParallel parallel = {}) { Dec(to, parallel); }
DSP_OP void DecrementMiddle(EAccumulator to, SParallel parallel = {}) { Decm(to, parallel); }
DSP_OP void Negate(EAccumulator to, SParallel parallel = {}) { Neg(to, parallel); }
DSP_OP void Absolute(EAccumulator to, SParallel parallel = {}) { Abs(to, parallel); }
DSP_OP void Clear(EAccumulator to, SParallel parallel = {}) { Clr(to, parallel); }
DSP_OP void RoundToMiddle(EAccumulator to, SParallel parallel = {}) { Clrl(to, parallel); }

DSP_OP void Compare(SParallel parallel = {}) { Cmp(parallel); }
DSP_OP void CompareRegister(EAccumulator left, ERegister right, SParallel parallel = {}) {
  Cmpaxh(left, right, parallel);
}
DSP_OP void Test(EAccumulator value, SParallel parallel = {}) { Tst(value, parallel); }
DSP_OP void TestRegister(ERegister value, SParallel parallel = {}) { Tstaxh(value, parallel); }
DSP_OP void TestProduct(SParallel parallel = {}) { Tstprod(parallel); }

DSP_OP void OnlyParallel(SParallel parallel = {}) { Nx(parallel); }
DSP_OP void ClearProduct(SParallel parallel = {}) { Clrp(parallel); }
DSP_OP void SquareAx0High(SParallel parallel = {}) { Mulaxh(parallel); }
DSP_OP void MultiplyPair(EOperand factors, SParallel parallel = {}) { Mul(factors, parallel); }
DSP_OP void MultiplyPairMoveLast(EOperand factors, EAccumulator sum, SParallel parallel = {}) {
  Mulmv(factors, sum, parallel);
}
DSP_OP void MultiplyPairMoveLastRounded(EOperand factors, EAccumulator sum,
                                        SParallel parallel = {}) {
  Mulmvz(factors, sum, parallel);
}
DSP_OP void MultiplyPairAddLast(EOperand factors, EAccumulator sum, SParallel parallel = {}) {
  Mulac(factors, sum, parallel);
}
DSP_OP void MultiplyRegisters(ERegister left, ERegister right, SParallel parallel = {}) {
  Mulx(left, right, parallel);
}
DSP_OP void MultiplyRegistersMoveLast(ERegister left, ERegister right, EAccumulator sum,
                                      SParallel parallel = {}) {
  Mulxmv(left, right, sum, parallel);
}
DSP_OP void MultiplyRegistersMoveLastRounded(ERegister left, ERegister right, EAccumulator sum,
                                             SParallel parallel = {}) {
  Mulxmvz(left, right, sum, parallel);
}
DSP_OP void MultiplyRegistersAddLast(ERegister left, ERegister right, EAccumulator sum,
                                     SParallel parallel = {}) {
  Mulxac(left, right, sum, parallel);
}
DSP_OP void MultiplyMiddle(EAccumulator left, ERegister right, SParallel parallel = {}) {
  Mulc(left, right, parallel);
}
DSP_OP void MultiplyMiddleMoveLast(EAccumulator left, ERegister right, EAccumulator sum,
                                   SParallel parallel = {}) {
  Mulcmv(left, right, sum, parallel);
}
DSP_OP void MultiplyMiddleMoveLastRounded(EAccumulator left, ERegister right, EAccumulator sum,
                                          SParallel parallel = {}) {
  Mulcmvz(left, right, sum, parallel);
}
DSP_OP void MultiplyMiddleAddLast(EAccumulator left, ERegister right, EAccumulator sum,
                                  SParallel parallel = {}) {
  Mulcac(left, right, sum, parallel);
}

DSP_OP void AddPairProduct(EOperand factors, SParallel parallel = {}) { Madd(factors, parallel); }
DSP_OP void SubtractPairProduct(EOperand factors, SParallel parallel = {}) {
  Msub(factors, parallel);
}
DSP_OP void AddRegisterProduct(ERegister left, ERegister right, SParallel parallel = {}) {
  Maddx(left, right, parallel);
}
DSP_OP void SubtractRegisterProduct(ERegister left, ERegister right, SParallel parallel = {}) {
  Msubx(left, right, parallel);
}
DSP_OP void AddMiddleProduct(EAccumulator left, ERegister right, SParallel parallel = {}) {
  Maddc(left, right, parallel);
}
DSP_OP void SubtractMiddleProduct(EAccumulator left, ERegister right, SParallel parallel = {}) {
  Msubc(left, right, parallel);
}

} // namespace op

DSP_OP void Use16Bits(op::SParallel parallel = {}) { Set16(parallel); }
DSP_OP void Use40Bits(op::SParallel parallel = {}) { Set40(parallel); }
DSP_OP void DoubleProducts(op::SParallel parallel = {}) { M2(parallel); }
DSP_OP void KeepProducts(op::SParallel parallel = {}) { M0(parallel); }
DSP_OP void SignedLowHalves(op::SParallel parallel = {}) { Clr15(parallel); }
DSP_OP void UnsignedLowHalves(op::SParallel parallel = {}) { Set15(parallel); }

DSP_OP void EnableInterrupts() { Sbset(3); }
DSP_OP void DisableInterrupts() { Sbclr(3); }
DSP_OP void EnableCpuInterrupt() { Sbset(5); }
DSP_OP void DisableCpuInterrupt() { Sbclr(5); }
[[noreturn]] DSP_OP void ReturnFromInterrupt() { op::Rti(); }

DSP_OP void SetStatusBit8() { Sbset(2); }
DSP_OP void ClearStatusBit10() { Sbclr(4); }
DSP_OP void SetStatusBit12() { Sbset(6); }
DSP_OP void ClearStatusBit12() { Sbclr(6); }

} // namespace dsp

#undef DSP_OP
#undef DSP_EXT
