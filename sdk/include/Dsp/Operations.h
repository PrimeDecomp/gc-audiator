/* SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Second names for the instructions, which say what they do. They are the same as those in
 * Instructions.h, which describe them: programs can use either.
 *
 *   DspLoadAddress(DSP_AR3, kCommands);                    DspLriAddress(DSP_AR3, kCommands);
 *   DspClear(DSP_ACC0, DspWithMove(DSP_AX1L, DSP_AC1M));   DspClr(DSP_ACC0, DspMv(DSP_AX1L,
 * DSP_AC1M)); */

#pragma once

#include "Dsp/Instructions.h"

/* Parallel operations. */
#define DspWithDecrement DspDr
#define DspWithIncrement DspIr
#define DspWithStep DspNr
#define DspWithMove DspMv
#define DspWithStore DspS
#define DspWithStoreStep DspSn
#define DspWithLoad DspL
#define DspWithLoadStep DspLn

/* Two at a time. Loads and stores go through $AR0, the first address, and $AR3, the second one: the
 * load comes first in LoadStore and the store in StoreLoad. Step is for the addresses that $IX0 or
 * $IX3 is added to, instead of 1. */
#define DspWithLoadStore DspLs
#define DspWithLoadStoreStepFirst DspLsn
#define DspWithLoadStoreStepSecond DspLsm
#define DspWithLoadStoreStepBoth DspLsnm
#define DspWithStoreLoad DspSl
#define DspWithStoreLoadStepFirst DspSln
#define DspWithStoreLoadStepSecond DspSlm
#define DspWithStoreLoadStepBoth DspSlnm
#define DspWithLoads DspLd
#define DspWithLoadsStepFirst DspLdn
#define DspWithLoadsStepSecond DspLdm
#define DspWithLoadsStepBoth DspLdnm
#define DspWithLoadPair DspLdax
#define DspWithLoadPairStepFirst DspLdaxn
#define DspWithLoadPairStepSecond DspLdaxm
#define DspWithLoadPairStepBoth DspLdaxnm

/* Address registers. */
#define DspDecrementAddress DspDar
#define DspIncrementAddress DspIar
#define DspSubtractStep DspSubarn
#define DspAddStep DspAddarn

/* Loops, and an instruction that only happens if a condition holds. */
#define DspRepeatNext DspLoop
#define DspRepeatNextTimes DspLoopi
#define DspBeginLoopTimes DspBeginLoopi
#define DspOnlyIf DspIfcc

/* Memory at an address register, which then stays, or changes by -1, by 1, or by its step. */
#define DspLoad DspLrr
#define DspLoadDecrement DspLrrd
#define DspLoadIncrement DspLrri
#define DspLoadStep DspLrrn
#define DspStore DspSrr
#define DspStoreDecrement DspSrrd
#define DspStoreIncrement DspSrri
#define DspStoreStep DspSrrn

/* The same for program memory. */
#define DspLoadProgram DspIlrr
#define DspLoadProgramDecrement DspIlrrd
#define DspLoadProgramIncrement DspIlrri
#define DspLoadProgramStep DspIlrrn

/* Addresses of functions, tables and variables. */
#define DspLoadAddress DspLriAddress
#define DspJumpTo DspJmpr
#define DspCallAt DspCallr

/* Constants. The short ones have 8 bits. */
#define DspAddConstant DspAddi
#define DspXorConstant DspXori
#define DspAndConstant DspAndi
#define DspOrConstant DspOri
#define DspCompareConstant DspCmpi
#define DspTestAllClear DspAndf
#define DspTestAllSet DspAndcf
#define DspAddShortConstant DspAddis
#define DspCompareShortConstant DspCmpis
#define DspLoadShortConstant DspLris

/* Shifts. Those without Arithmetic move in zeros. By is for a register, and Other for the middle of
 * the other accumulator. */
#define DspShiftLeft DspLsl
#define DspShiftRight DspLsr
#define DspArithmeticShiftLeft DspAsl
#define DspArithmeticShiftRight DspAsr
#define DspShiftLeft16 DspLsl16
#define DspShiftRight16 DspLsr16
#define DspArithmeticShiftRight16 DspAsr16
#define DspShiftFirstByOther DspLsrn
#define DspArithmeticShiftFirstByOther DspAsrn
#define DspShiftRightBy DspLsrnrx
#define DspArithmeticShiftRightBy DspAsrnrx
#define DspShiftRightByOther DspLsrnr
#define DspArithmeticShiftRightByOther DspAsrnr

/* Logic, on the middle of an accumulator. */
#define DspXorRegister DspXorr
#define DspAndRegister DspAndr
#define DspOrRegister DspOrr
#define DspXorOther DspXorc
#define DspAndOther DspAndc
#define DspOrOther DspOrc
#define DspInvert DspNot

/* Arithmetic. Pairs are $AX0 and $AX1, and Other is the other accumulator. */
#define DspAddRegister DspAddr
#define DspAddPair DspAddax
#define DspAddPairLow DspAddaxl
#define DspAddOther DspAdd
#define DspAddProduct DspAddp
#define DspAddPairToProductRounded DspAddpaxz
#define DspSubtractRegister DspSubr
#define DspSubtractPair DspSubax
#define DspSubtractOther DspSub
#define DspSubtractProduct DspSubp
#define DspMoveRegister DspMovr
#define DspMovePair DspMovax
#define DspMoveOther DspMov
#define DspMoveProduct DspMovp
#define DspMoveProductRounded DspMovpz
#define DspMoveNegatedProduct DspMovnp
#define DspIncrement DspInc
#define DspIncrementMiddle DspIncm
#define DspDecrement DspDec
#define DspDecrementMiddle DspDecm
#define DspNegate DspNeg
#define DspAbsolute DspAbs
#define DspClear DspClr
#define DspRoundToMiddle DspClrl

/* Tests. */
#define DspCompare DspCmp
#define DspCompareRegister DspCmpaxh
#define DspTest DspTst
#define DspTestRegister DspTstaxh
#define DspTestProduct DspTstprod

/* Products. The endings say what happens to the last product before, with an accumulator. */
#define DspOnlyParallel DspNx
#define DspClearProduct DspClrp
#define DspSquareAx0High DspMulaxh
#define DspMultiplyPair DspMul
#define DspMultiplyPairMoveLast DspMulmv
#define DspMultiplyPairMoveLastRounded DspMulmvz
#define DspMultiplyPairAddLast DspMulac
#define DspMultiplyRegisters DspMulx
#define DspMultiplyRegistersMoveLast DspMulxmv
#define DspMultiplyRegistersMoveLastRounded DspMulxmvz
#define DspMultiplyRegistersAddLast DspMulxac
#define DspMultiplyMiddle DspMulc
#define DspMultiplyMiddleMoveLast DspMulcmv
#define DspMultiplyMiddleMoveLastRounded DspMulcmvz
#define DspMultiplyMiddleAddLast DspMulcac

/* Products that are added to the last one, or subtracted from it. */
#define DspAddPairProduct DspMadd
#define DspSubtractPairProduct DspMsub
#define DspAddRegisterProduct DspMaddx
#define DspSubtractRegisterProduct DspMsubx
#define DspAddMiddleProduct DspMaddc
#define DspSubtractMiddleProduct DspMsubc

/* Modes. Loading the middle of an accumulator changes only that with 16 bits, and all of it
 * with 40. The compiler needs 16-bit mode, products that are not doubled and unsigned low halves
 * everywhere but in programs that only do what Registers.h describes. */
#define DspUse16Bits DspSet16
#define DspUse40Bits DspSet40
#define DspDoubleProducts DspM2
#define DspKeepProducts DspM0
#define DspSignedLowHalves DspClr15
#define DspUnsignedLowHalves DspSet15

/* Interrupts: number 7 has its own switch. */
#define DspEnableInterrupts() DspSbset(3)
#define DspDisableInterrupts() DspSbclr(3)
#define DspEnableCpuInterrupt() DspSbset(5)
#define DspDisableCpuInterrupt() DspSbclr(5)
#define DspReturnFromInterrupt DspRti

/* Bits of $SR that programs set at the start, with a purpose that is not known. */
#define DspSetStatusBit8() DspSbset(2)
#define DspClearStatusBit10() DspSbclr(4)
#define DspSetStatusBit12() DspSbset(6)
#define DspClearStatusBit12() DspSbclr(6)
