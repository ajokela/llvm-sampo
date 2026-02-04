//===-- SampoFrameLowering.h - Define frame lowering for Sampo --*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This class implements Sampo-specific bits of TargetFrameLowering class.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_SAMPO_SAMPOFRAMELOWERING_H
#define LLVM_LIB_TARGET_SAMPO_SAMPOFRAMELOWERING_H

#include "llvm/CodeGen/TargetFrameLowering.h"

namespace llvm {

class SampoSubtarget;

class SampoFrameLowering : public TargetFrameLowering {
public:
  explicit SampoFrameLowering(const SampoSubtarget &STI);

  /// Emit prologue code for the function.
  void emitPrologue(MachineFunction &MF,
                    MachineBasicBlock &MBB) const override;

  /// Emit epilogue code for the function.
  void emitEpilogue(MachineFunction &MF,
                    MachineBasicBlock &MBB) const override;

  /// Returns true if the target will correctly handle shrink wrapping.
  bool enableShrinkWrapping(const MachineFunction &MF) const override {
    return true;
  }

  /// Determine which of the bits in the callee-saved registers are actually
  /// used by the function.
  bool spillCalleeSavedRegisters(MachineBasicBlock &MBB,
                                 MachineBasicBlock::iterator MI,
                                 ArrayRef<CalleeSavedInfo> CSI,
                                 const TargetRegisterInfo *TRI) const override;

  bool
  restoreCalleeSavedRegisters(MachineBasicBlock &MBB,
                              MachineBasicBlock::iterator MI,
                              MutableArrayRef<CalleeSavedInfo> CSI,
                              const TargetRegisterInfo *TRI) const override;

  /// Return true if the specified function should have a dedicated frame
  /// pointer register.
  bool hasFPImpl(const MachineFunction &MF) const override;

  /// Return true if the stack pointer can be changed during the lifetime
  /// of the function.
  bool hasReservedCallFrame(const MachineFunction &MF) const override;

  MachineBasicBlock::iterator
  eliminateCallFramePseudoInstr(MachineFunction &MF, MachineBasicBlock &MBB,
                                MachineBasicBlock::iterator MI) const override;

  /// Determine the amount of stack space to allocate in the prologue.
  void determineCalleeSaves(MachineFunction &MF, BitVector &SavedRegs,
                            RegScavenger *RS = nullptr) const override;

private:
  const SampoSubtarget &STI;
};

} // namespace llvm

#endif // LLVM_LIB_TARGET_SAMPO_SAMPOFRAMELOWERING_H
