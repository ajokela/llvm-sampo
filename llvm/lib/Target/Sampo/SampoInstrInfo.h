//===-- SampoInstrInfo.h - Sampo Instruction Information --------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file contains the Sampo implementation of the TargetInstrInfo class.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_SAMPO_SAMPOINSTRINFO_H
#define LLVM_LIB_TARGET_SAMPO_SAMPOINSTRINFO_H

#include "Sampo.h"
#include "SampoRegisterInfo.h"
#include "llvm/CodeGen/TargetInstrInfo.h"

#define GET_INSTRINFO_HEADER
#include "SampoGenInstrInfo.inc"

namespace llvm {

class SampoSubtarget;

class SampoInstrInfo : public SampoGenInstrInfo {
public:
  explicit SampoInstrInfo(const SampoSubtarget &STI);

  const SampoRegisterInfo &getRegisterInfo() const { return RI; }

  /// Copy values between general purpose registers.
  void copyPhysReg(MachineBasicBlock &MBB, MachineBasicBlock::iterator MI,
                   const DebugLoc &DL, Register DestReg, Register SrcReg,
                   bool KillSrc, bool RenamableDest = false,
                   bool RenamableSrc = false) const override;

  /// Store a register to a stack slot.
  void storeRegToStackSlot(MachineBasicBlock &MBB,
                           MachineBasicBlock::iterator MI, Register SrcReg,
                           bool IsKill, int FrameIndex,
                           const TargetRegisterClass *RC, Register VReg,
                           MachineInstr::MIFlag Flags = MachineInstr::NoFlags) const override;

  /// Load a register from a stack slot.
  void loadRegFromStackSlot(MachineBasicBlock &MBB,
                            MachineBasicBlock::iterator MI, Register DestReg,
                            int FrameIndex, const TargetRegisterClass *RC,
                            Register VReg, unsigned SubReg = 0,
                            MachineInstr::MIFlag Flags = MachineInstr::NoFlags) const override;

  /// Analyze the branching code at the end of MBB.
  bool analyzeBranch(MachineBasicBlock &MBB, MachineBasicBlock *&TBB,
                     MachineBasicBlock *&FBB,
                     SmallVectorImpl<MachineOperand> &Cond,
                     bool AllowModify = false) const override;

  /// Insert branch code at the end of MBB.
  unsigned insertBranch(MachineBasicBlock &MBB, MachineBasicBlock *TBB,
                        MachineBasicBlock *FBB, ArrayRef<MachineOperand> Cond,
                        const DebugLoc &DL,
                        int *BytesAdded = nullptr) const override;

  /// Remove the branching code at the end of MBB.
  unsigned removeBranch(MachineBasicBlock &MBB,
                        int *BytesRemoved = nullptr) const override;

  /// Reverse the condition of a branch instruction.
  bool reverseBranchCondition(
      SmallVectorImpl<MachineOperand> &Cond) const override;

  /// Get the size in bytes of a machine instruction.
  unsigned getInstSizeInBytes(const MachineInstr &MI) const override;

  /// Insert an indirect branch for when a direct branch is out of range.
  void insertIndirectBranch(MachineBasicBlock &MBB,
                            MachineBasicBlock &NewDestBB,
                            MachineBasicBlock &RestoreBB,
                            const DebugLoc &DL, int64_t BrOffset = 0,
                            RegScavenger *RS = nullptr) const override;

  /// Check if an unconditional branch needs to be relaxed.
  bool isBranchOffsetInRange(unsigned BranchOpc,
                             int64_t BrOffset) const override;

  /// Get the destination basic block of a branch instruction.
  MachineBasicBlock *getBranchDestBlock(const MachineInstr &MI) const override;

private:
  const SampoSubtarget &STI;
  SampoRegisterInfo RI;
};

} // namespace llvm

#endif // LLVM_LIB_TARGET_SAMPO_SAMPOINSTRINFO_H
