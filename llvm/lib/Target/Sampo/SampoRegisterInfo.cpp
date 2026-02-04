//===-- SampoRegisterInfo.cpp - Sampo Register Information ----------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file contains the Sampo implementation of the TargetRegisterInfo class.
//
//===----------------------------------------------------------------------===//

#include "SampoRegisterInfo.h"
#include "SampoFrameLowering.h"
#include "SampoInstrInfo.h"
#include "SampoSubtarget.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/RegisterScavenging.h"
#include "llvm/CodeGen/TargetFrameLowering.h"
#include "llvm/Support/Debug.h"

using namespace llvm;

#define GET_REGINFO_TARGET_DESC
#include "SampoGenRegisterInfo.inc"

#define DEBUG_TYPE "sampo-reginfo"

SampoRegisterInfo::SampoRegisterInfo(const SampoSubtarget &STI)
    : SampoGenRegisterInfo(Sampo::R1, /*DwarfFlavour=*/0, /*EHFlavour=*/0,
                           /*PC=*/Sampo::PC, /*HwMode=*/0),
      STI(STI) {}

const MCPhysReg *
SampoRegisterInfo::getCalleeSavedRegs(const MachineFunction *MF) const {
  return Sampo_CSR_SaveList;
}

const uint32_t *
SampoRegisterInfo::getCallPreservedMask(const MachineFunction &MF,
                                        CallingConv::ID CC) const {
  return Sampo_CSR_RegMask;
}

BitVector SampoRegisterInfo::getReservedRegs(const MachineFunction &MF) const {
  BitVector Reserved(getNumRegs());

  // R0 (ZERO) is hardwired to zero
  Reserved.set(Sampo::R0);

  // R2 (SP) is the stack pointer
  Reserved.set(Sampo::R2);

  // PC is not directly accessible
  Reserved.set(Sampo::PC);

  // FLAGS register is not allocatable
  Reserved.set(Sampo::FLAGS);

  // Flag pseudo-registers
  Reserved.set(Sampo::NF);
  Reserved.set(Sampo::ZF);
  Reserved.set(Sampo::CF);
  Reserved.set(Sampo::VF);
  Reserved.set(Sampo::HF);
  Reserved.set(Sampo::IF);

  // Note: Fake registers for i32/i64/i128 are NOT reserved.
  // They are allocatable so the register allocator can assign multiple
  // multi-word values to different fake registers. These fake registers
  // don't represent real hardware; they're just placeholders that will
  // be spilled when needed.

  return Reserved;
}

bool SampoRegisterInfo::eliminateFrameIndex(MachineBasicBlock::iterator MI,
                                            int SPAdj, unsigned FIOperandNum,
                                            RegScavenger *RS) const {
  MachineInstr &MInstr = *MI;
  MachineFunction &MF = *MInstr.getParent()->getParent();
  MachineFrameInfo &MFI = MF.getFrameInfo();
  const SampoInstrInfo &TII = *STI.getInstrInfo();

  int FrameIndex = MInstr.getOperand(FIOperandNum).getIndex();
  uint64_t StackSize = MFI.getStackSize();
  int64_t Offset = MFI.getObjectOffset(FrameIndex);

  // Calculate the final offset from SP
  // Stack grows down, so positive offsets go up (toward higher addresses)
  Offset += StackSize + SPAdj;

  // Get the base register (SP)
  Register BaseReg = Sampo::R2;

  // Adjust the operand
  MInstr.getOperand(FIOperandNum).ChangeToRegister(BaseReg, false);

  // Find the immediate operand and add the offset
  // This depends on the instruction format
  unsigned ImmOperandNum = FIOperandNum + 1;
  if (ImmOperandNum < MInstr.getNumOperands() &&
      MInstr.getOperand(ImmOperandNum).isImm()) {
    int64_t ImmOffset = MInstr.getOperand(ImmOperandNum).getImm();
    MInstr.getOperand(ImmOperandNum).setImm(ImmOffset + Offset);
  } else {
    // For instructions without an immediate offset operand,
    // we may need to insert additional instructions
    // For now, handle the common case where offset fits
  }

  return false;
}

Register SampoRegisterInfo::getFrameRegister(const MachineFunction &MF) const {
  const SampoFrameLowering *TFI = STI.getFrameLowering();
  if (TFI->hasFP(MF))
    return Sampo::R12;  // S0 as frame pointer if needed
  return Sampo::R2;     // SP otherwise
}
