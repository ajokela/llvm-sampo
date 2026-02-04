//===-- SampoMachineFunctionInfo.h - Sampo Machine Function Info -*- C++ -*-=//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file declares Sampo-specific per-machine-function information.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_SAMPO_SAMPOMACHINEFUNCTIONINFO_H
#define LLVM_LIB_TARGET_SAMPO_SAMPOMACHINEFUNCTIONINFO_H

#include "llvm/CodeGen/MachineFunction.h"

namespace llvm {

/// SampoFunctionInfo - This class is derived from MachineFunctionInfo and
/// contains private Sampo-specific information for each MachineFunction.
class SampoFunctionInfo : public MachineFunctionInfo {
public:
  SampoFunctionInfo() = default;

  explicit SampoFunctionInfo(const Function &F, const SampoSubtarget *STI) {}

  MachineFunctionInfo *
  clone(BumpPtrAllocator &Allocator, MachineFunction &DestMF,
        const DenseMap<MachineBasicBlock *, MachineBasicBlock *> &Src2DstMBB)
      const override {
    return DestMF.cloneInfo<SampoFunctionInfo>(*this);
  }

  /// Returns the size of the portion of the stack frame dedicated to
  /// variable-sized objects.
  unsigned getVarArgsFrameIndex() const { return VarArgsFrameIndex; }
  void setVarArgsFrameIndex(unsigned FI) { VarArgsFrameIndex = FI; }

  /// Returns the size of saved callee-saved registers.
  unsigned getCalleeSavedStackSize() const { return CalleeSavedStackSize; }
  void setCalleeSavedStackSize(unsigned Size) { CalleeSavedStackSize = Size; }

  /// Return true if this function has made calls.
  bool hasCalls() const { return HasCalls; }
  void setHasCalls(bool V) { HasCalls = V; }

private:
  unsigned VarArgsFrameIndex = 0;
  unsigned CalleeSavedStackSize = 0;
  bool HasCalls = false;
};

} // namespace llvm

#endif // LLVM_LIB_TARGET_SAMPO_SAMPOMACHINEFUNCTIONINFO_H
