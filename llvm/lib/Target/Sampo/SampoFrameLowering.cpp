//===-- SampoFrameLowering.cpp - Sampo Frame Lowering ---------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file contains the Sampo implementation of TargetFrameLowering class.
//
// Sampo Stack Frame Layout:
//
// High addresses
// ┌──────────────────┐
// │ Incoming args    │  ← Arguments passed on stack
// ├──────────────────┤
// │ Return address   │  ← Saved by PUSH RA in prologue
// ├──────────────────┤
// │ Saved S0-S3      │  ← Callee-saved registers
// ├──────────────────┤
// │ Local variables  │  ← Stack frame
// ├──────────────────┤
// │ Outgoing args    │  ← Arguments for called functions
// └──────────────────┘  ← SP
// Low addresses
//
//===----------------------------------------------------------------------===//

#include "SampoFrameLowering.h"
#include "SampoInstrInfo.h"
#include "SampoMachineFunctionInfo.h"
#include "SampoSubtarget.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/RegisterScavenging.h"

using namespace llvm;

#define DEBUG_TYPE "sampo-frame-lowering"

SampoFrameLowering::SampoFrameLowering(const SampoSubtarget &STI)
    : TargetFrameLowering(TargetFrameLowering::StackGrowsDown,
                          /*StackAlignment=*/Align(2),
                          /*LocalAreaOffset=*/0),
      STI(STI) {}

void SampoFrameLowering::emitPrologue(MachineFunction &MF,
                                      MachineBasicBlock &MBB) const {
  MachineFrameInfo &MFI = MF.getFrameInfo();
  const SampoInstrInfo &TII = *STI.getInstrInfo();
  MachineBasicBlock::iterator MBBI = MBB.begin();
  DebugLoc DL;

  if (MBBI != MBB.end())
    DL = MBBI->getDebugLoc();

  // Calculate the stack size
  uint64_t StackSize = MFI.getStackSize();

  if (StackSize == 0)
    return;

  // Adjust stack pointer: SP = SP - StackSize
  // For small offsets, use ADDI; for larger offsets, use ADDIX
  if (StackSize <= 128) {
    BuildMI(MBB, MBBI, DL, TII.get(Sampo::ADDI), Sampo::R2)
        .addReg(Sampo::R2)
        .addImm(-static_cast<int64_t>(StackSize))
        .setMIFlag(MachineInstr::FrameSetup);
  } else {
    BuildMI(MBB, MBBI, DL, TII.get(Sampo::ADDIX), Sampo::R2)
        .addReg(Sampo::R2)
        .addImm(-static_cast<int64_t>(StackSize))
        .setMIFlag(MachineInstr::FrameSetup);
  }
}

void SampoFrameLowering::emitEpilogue(MachineFunction &MF,
                                      MachineBasicBlock &MBB) const {
  MachineFrameInfo &MFI = MF.getFrameInfo();
  const SampoInstrInfo &TII = *STI.getInstrInfo();
  MachineBasicBlock::iterator MBBI = MBB.getLastNonDebugInstr();
  DebugLoc DL;

  if (MBBI != MBB.end())
    DL = MBBI->getDebugLoc();

  // Calculate the stack size
  uint64_t StackSize = MFI.getStackSize();

  if (StackSize == 0)
    return;

  // Deallocate stack frame: SP = SP + StackSize
  if (StackSize <= 127) {
    BuildMI(MBB, MBBI, DL, TII.get(Sampo::ADDI), Sampo::R2)
        .addReg(Sampo::R2)
        .addImm(StackSize)
        .setMIFlag(MachineInstr::FrameDestroy);
  } else {
    BuildMI(MBB, MBBI, DL, TII.get(Sampo::ADDIX), Sampo::R2)
        .addReg(Sampo::R2)
        .addImm(StackSize)
        .setMIFlag(MachineInstr::FrameDestroy);
  }
}

bool SampoFrameLowering::spillCalleeSavedRegisters(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator MI,
    ArrayRef<CalleeSavedInfo> CSI, const TargetRegisterInfo *TRI) const {

  if (CSI.empty())
    return true;

  MachineFunction &MF = *MBB.getParent();
  const SampoInstrInfo &TII = *STI.getInstrInfo();
  DebugLoc DL;

  if (MI != MBB.end())
    DL = MI->getDebugLoc();

  // Push callee-saved registers
  for (const CalleeSavedInfo &I : CSI) {
    Register Reg = I.getReg();

    // Push Reg
    BuildMI(MBB, MI, DL, TII.get(Sampo::PUSH))
        .addReg(Reg, getKillRegState(true))
        .setMIFlag(MachineInstr::FrameSetup);
  }

  return true;
}

bool SampoFrameLowering::restoreCalleeSavedRegisters(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator MI,
    MutableArrayRef<CalleeSavedInfo> CSI, const TargetRegisterInfo *TRI) const {

  if (CSI.empty())
    return true;

  MachineFunction &MF = *MBB.getParent();
  const SampoInstrInfo &TII = *STI.getInstrInfo();
  DebugLoc DL;

  if (MI != MBB.end())
    DL = MI->getDebugLoc();

  // Pop callee-saved registers in reverse order
  for (auto I = CSI.rbegin(), E = CSI.rend(); I != E; ++I) {
    Register Reg = I->getReg();

    // Pop into Reg
    BuildMI(MBB, MI, DL, TII.get(Sampo::POP), Reg)
        .setMIFlag(MachineInstr::FrameDestroy);
  }

  return true;
}

bool SampoFrameLowering::hasFPImpl(const MachineFunction &MF) const {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  return MFI.isFrameAddressTaken() || MFI.hasVarSizedObjects();
}

bool SampoFrameLowering::hasReservedCallFrame(const MachineFunction &MF) const {
  // We reserve space for the maximum call frame in the prologue
  return !MF.getFrameInfo().hasVarSizedObjects();
}

MachineBasicBlock::iterator SampoFrameLowering::eliminateCallFramePseudoInstr(
    MachineFunction &MF, MachineBasicBlock &MBB,
    MachineBasicBlock::iterator MI) const {

  const SampoInstrInfo &TII = *STI.getInstrInfo();
  DebugLoc DL = MI->getDebugLoc();

  if (!hasReservedCallFrame(MF)) {
    // If we have variable-sized allocas, we need to adjust the stack
    int64_t Amount = MI->getOperand(0).getImm();

    if (Amount != 0) {
      unsigned Opc = MI->getOpcode();
      bool IsSub = (Opc == Sampo::ADJCALLSTACKDOWN);

      if (IsSub)
        Amount = -Amount;

      if (Amount >= -128 && Amount <= 127) {
        BuildMI(MBB, MI, DL, TII.get(Sampo::ADDI), Sampo::R2)
            .addReg(Sampo::R2)
            .addImm(Amount);
      } else {
        BuildMI(MBB, MI, DL, TII.get(Sampo::ADDIX), Sampo::R2)
            .addReg(Sampo::R2)
            .addImm(Amount);
      }
    }
  }

  return MBB.erase(MI);
}

void SampoFrameLowering::determineCalleeSaves(MachineFunction &MF,
                                              BitVector &SavedRegs,
                                              RegScavenger *RS) const {
  TargetFrameLowering::determineCalleeSaves(MF, SavedRegs, RS);

  const MachineFrameInfo &MFI = MF.getFrameInfo();

  // If the function calls other functions, we need to save RA
  if (MFI.hasCalls())
    SavedRegs.set(Sampo::R1);
}
