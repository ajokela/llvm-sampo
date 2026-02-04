//===-- SampoTargetTransformInfo.h - Sampo TTI ------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_SAMPO_SAMPOTARGETTRANSFORMINFO_H
#define LLVM_LIB_TARGET_SAMPO_SAMPOTARGETTRANSFORMINFO_H

#include "SampoSubtarget.h"
#include "SampoTargetMachine.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/CodeGen/BasicTTIImpl.h"

namespace llvm {

class SampoTTIImpl : public BasicTTIImplBase<SampoTTIImpl> {
  using BaseT = BasicTTIImplBase<SampoTTIImpl>;
  using TTI = TargetTransformInfo;
  friend BaseT;

  const SampoSubtarget *ST;
  const SampoTargetLowering *TLI;

  const SampoSubtarget *getST() const { return ST; }
  const SampoTargetLowering *getTLI() const { return TLI; }

public:
  explicit SampoTTIImpl(const SampoTargetMachine *TM, const Function &F)
      : BaseT(TM, F.getDataLayout()), ST(TM->getSubtargetImpl(F)),
        TLI(ST->getTargetLowering()) {}

  unsigned getNumberOfRegisters(unsigned ClassID) const override {
    // We have 14 allocatable GPRs (R1, R3-R15, excluding R0 and R2)
    return 14;
  }

  TypeSize getRegisterBitWidth(TargetTransformInfo::RegisterKind K) const override {
    return TypeSize::getFixed(16);
  }

  unsigned getMaxInterleaveFactor(ElementCount VF) const override {
    return 1;
  }

  InstructionCost getArithmeticInstrCost(
      unsigned Opcode, Type *Ty,
      TTI::TargetCostKind CostKind = TTI::TCK_RecipThroughput,
      TTI::OperandValueInfo Opd1Info = {TTI::OK_AnyValue, TTI::OP_None},
      TTI::OperandValueInfo Opd2Info = {TTI::OK_AnyValue, TTI::OP_None},
      ArrayRef<const Value *> Args = {},
      const Instruction *CxtI = nullptr) const override {
    // 32-bit operations are expensive (require multi-instruction sequences)
    if (Ty->isIntegerTy(32))
      return 4;
    if (Ty->isIntegerTy(64))
      return 8;
    return BaseT::getArithmeticInstrCost(Opcode, Ty, CostKind, Opd1Info,
                                         Opd2Info, Args, CxtI);
  }

  InstructionCost getMemoryOpCost(unsigned Opcode, Type *Src, Align Alignment,
                                  unsigned AddressSpace,
                                  TTI::TargetCostKind CostKind,
                                  TTI::OperandValueInfo OpInfo = {TTI::OK_AnyValue, TTI::OP_None},
                                  const Instruction *I = nullptr) const override {
    // Memory operations are relatively cheap
    return 1;
  }

  bool shouldBuildLookupTables() const override {
    // Tables are memory-intensive, not great for 64KB address space
    return false;
  }

  unsigned getFlatAddressSpace() const override {
    return 0;
  }
};

} // namespace llvm

#endif // LLVM_LIB_TARGET_SAMPO_SAMPOTARGETTRANSFORMINFO_H
