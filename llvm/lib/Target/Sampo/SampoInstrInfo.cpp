//===-- SampoInstrInfo.cpp - Sampo Instruction Information ----------------===//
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

#include "SampoInstrInfo.h"
#include "SampoSubtarget.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineMemOperand.h"
#include "llvm/MC/TargetRegistry.h"

using namespace llvm;

#define GET_INSTRINFO_CTOR_DTOR
#include "SampoGenInstrInfo.inc"

#define DEBUG_TYPE "sampo-instr-info"

SampoInstrInfo::SampoInstrInfo(const SampoSubtarget &STI)
    : SampoGenInstrInfo(STI, RI, Sampo::ADJCALLSTACKDOWN, Sampo::ADJCALLSTACKUP,
                        /*CatchRetOpcode=*/0, Sampo::RET),
      STI(STI), RI(STI) {}

void SampoInstrInfo::copyPhysReg(MachineBasicBlock &MBB,
                                 MachineBasicBlock::iterator MI,
                                 const DebugLoc &DL, Register DestReg,
                                 Register SrcReg, bool KillSrc,
                                 bool RenamableDest, bool RenamableSrc) const {
  // Use MOV instruction for register copies
  // MOV is equivalent to ADD Rd, Rs, R0 (where R0 = 0)
  BuildMI(MBB, MI, DL, get(Sampo::MOV), DestReg)
      .addReg(SrcReg, getKillRegState(KillSrc));
}

void SampoInstrInfo::storeRegToStackSlot(MachineBasicBlock &MBB,
                                         MachineBasicBlock::iterator MI,
                                         Register SrcReg, bool IsKill,
                                         int FrameIndex,
                                         const TargetRegisterClass *RC,
                                         Register VReg,
                                         MachineInstr::MIFlag Flags) const {
  MachineFunction &MF = *MBB.getParent();
  MachineFrameInfo &MFI = MF.getFrameInfo();
  DebugLoc DL;

  if (MI != MBB.end())
    DL = MI->getDebugLoc();

  // Create a memory operand for the stack slot
  MachinePointerInfo PtrInfo = MachinePointerInfo::getFixedStack(MF, FrameIndex);
  MachineMemOperand *MMO = MF.getMachineMemOperand(
      PtrInfo, MachineMemOperand::MOStore, MFI.getObjectSize(FrameIndex),
      MFI.getObjectAlign(FrameIndex));

  // Check if this is a 16-bit GPR-like register class
  // Accept GPR and all its subclasses
  if (Sampo::GPRRegClass.hasSubClassEq(RC) ||
      Sampo::GPRnoSPRegClass.hasSubClassEq(RC) ||
      Sampo::GPRnoZeroRegClass.hasSubClassEq(RC) ||
      Sampo::GPRAllRegClass.hasSubClassEq(RC) ||
      Sampo::PtrRegsRegClass.hasSubClassEq(RC) ||
      Sampo::SPRegRegClass.hasSubClassEq(RC) ||
      Sampo::RARegRegClass.hasSubClassEq(RC) ||
      Sampo::ArgRegsRegClass.hasSubClassEq(RC) ||
      Sampo::CallerSavedRegClass.hasSubClassEq(RC) ||
      Sampo::CalleeSavedRegClass.hasSubClassEq(RC)) {
    // Store 16-bit GPR using SWX with stack pointer offset
    BuildMI(MBB, MI, DL, get(Sampo::SWX))
        .addReg(Sampo::R2)  // Base register (SP)
        .addFrameIndex(FrameIndex)
        .addReg(SrcReg, getKillRegState(IsKill))
        .addMemOperand(MMO)
        .setMIFlag(Flags);
    return;
  }

  llvm_unreachable("Cannot store this register class to stack slot");
}

void SampoInstrInfo::loadRegFromStackSlot(MachineBasicBlock &MBB,
                                          MachineBasicBlock::iterator MI,
                                          Register DestReg, int FrameIndex,
                                          const TargetRegisterClass *RC,
                                          Register VReg, unsigned SubReg,
                                          MachineInstr::MIFlag Flags) const {
  MachineFunction &MF = *MBB.getParent();
  MachineFrameInfo &MFI = MF.getFrameInfo();
  DebugLoc DL;

  if (MI != MBB.end())
    DL = MI->getDebugLoc();

  // Create a memory operand for the stack slot
  MachinePointerInfo PtrInfo = MachinePointerInfo::getFixedStack(MF, FrameIndex);
  MachineMemOperand *MMO = MF.getMachineMemOperand(
      PtrInfo, MachineMemOperand::MOLoad, MFI.getObjectSize(FrameIndex),
      MFI.getObjectAlign(FrameIndex));

  // Check if this is a 16-bit GPR-like register class
  // Accept GPR and all its subclasses
  if (Sampo::GPRRegClass.hasSubClassEq(RC) ||
      Sampo::GPRnoSPRegClass.hasSubClassEq(RC) ||
      Sampo::GPRnoZeroRegClass.hasSubClassEq(RC) ||
      Sampo::GPRAllRegClass.hasSubClassEq(RC) ||
      Sampo::PtrRegsRegClass.hasSubClassEq(RC) ||
      Sampo::SPRegRegClass.hasSubClassEq(RC) ||
      Sampo::RARegRegClass.hasSubClassEq(RC) ||
      Sampo::ArgRegsRegClass.hasSubClassEq(RC) ||
      Sampo::CallerSavedRegClass.hasSubClassEq(RC) ||
      Sampo::CalleeSavedRegClass.hasSubClassEq(RC)) {
    // Load 16-bit GPR using LWX
    BuildMI(MBB, MI, DL, get(Sampo::LWX), DestReg)
        .addReg(Sampo::R2)  // Base register (SP)
        .addFrameIndex(FrameIndex)
        .addMemOperand(MMO)
        .setMIFlag(Flags);
    return;
  }

  llvm_unreachable("Cannot load this register class from stack slot");
}

bool SampoInstrInfo::analyzeBranch(MachineBasicBlock &MBB,
                                   MachineBasicBlock *&TBB,
                                   MachineBasicBlock *&FBB,
                                   SmallVectorImpl<MachineOperand> &Cond,
                                   bool AllowModify) const {
  TBB = nullptr;
  FBB = nullptr;

  MachineBasicBlock::iterator I = MBB.getLastNonDebugInstr();
  if (I == MBB.end())
    return false;

  if (!I->isBranch())
    return false;

  // Helper lambda to check if an opcode is a conditional branch
  auto isCondBranch = [](unsigned Opc) {
    switch (Opc) {
    case Sampo::BEQ:
    case Sampo::BNE:
    case Sampo::BLT:
    case Sampo::BGE:
    case Sampo::BLTU:
    case Sampo::BGEU:
    case Sampo::BMI:
    case Sampo::BPL:
    case Sampo::BVS:
    case Sampo::BVC:
    case Sampo::BCS:
    case Sampo::BCC:
    case Sampo::BGT:
    case Sampo::BLE:
    case Sampo::BHI:
    case Sampo::BLS:
      return true;
    default:
      return false;
    }
  };

  // Get the last instruction
  MachineInstr *LastInst = &*I;
  unsigned LastOpc = LastInst->getOpcode();

  // If the last instruction is an unconditional jump, check for a conditional
  // branch before it.
  if (LastOpc == Sampo::J || LastOpc == Sampo::JX || LastOpc == Sampo::PseudoJX) {
    // Look for a conditional branch before the unconditional jump
    if (I != MBB.begin()) {
      --I;
      MachineInstr *PrevInst = &*I;
      unsigned PrevOpc = PrevInst->getOpcode();

      if (isCondBranch(PrevOpc)) {
        // We have: conditional branch followed by unconditional jump
        // TBB = conditional target, FBB = unconditional target
        TBB = PrevInst->getOperand(0).getMBB();
        FBB = LastInst->getOperand(0).getMBB();
        Cond.push_back(MachineOperand::CreateImm(PrevOpc));
        return false;
      }
    }

    // Just an unconditional branch
    TBB = LastInst->getOperand(0).getMBB();
    return false;
  }

  // Indirect branch - can't analyze
  if (LastOpc == Sampo::JR)
    return true;

  // Handle a single conditional branch (falls through to next block)
  if (isCondBranch(LastOpc)) {
    TBB = LastInst->getOperand(0).getMBB();
    Cond.push_back(MachineOperand::CreateImm(LastOpc));
    return false;
  }

  // Unknown branch instruction
  return true;
}

unsigned SampoInstrInfo::insertBranch(MachineBasicBlock &MBB,
                                      MachineBasicBlock *TBB,
                                      MachineBasicBlock *FBB,
                                      ArrayRef<MachineOperand> Cond,
                                      const DebugLoc &DL,
                                      int *BytesAdded) const {
  if (BytesAdded)
    *BytesAdded = 0;

  // Unconditional branch
  if (Cond.empty()) {
    BuildMI(&MBB, DL, get(Sampo::J)).addMBB(TBB);
    if (BytesAdded)
      *BytesAdded += 2;
    return 1;
  }

  // Conditional branch
  unsigned Opc = Cond[0].getImm();
  BuildMI(&MBB, DL, get(Opc)).addMBB(TBB);
  if (BytesAdded)
    *BytesAdded += 2;

  if (FBB) {
    BuildMI(&MBB, DL, get(Sampo::J)).addMBB(FBB);
    if (BytesAdded)
      *BytesAdded += 2;
    return 2;
  }

  return 1;
}

unsigned SampoInstrInfo::removeBranch(MachineBasicBlock &MBB,
                                      int *BytesRemoved) const {
  if (BytesRemoved)
    *BytesRemoved = 0;

  MachineBasicBlock::iterator I = MBB.getLastNonDebugInstr();
  if (I == MBB.end())
    return 0;

  if (!I->isBranch())
    return 0;

  // Remove the branch
  if (BytesRemoved)
    *BytesRemoved += I->getDesc().getSize();
  I->eraseFromParent();

  I = MBB.getLastNonDebugInstr();
  if (I == MBB.end())
    return 1;

  if (!I->isBranch())
    return 1;

  // Remove the second branch if present
  if (BytesRemoved)
    *BytesRemoved += I->getDesc().getSize();
  I->eraseFromParent();

  return 2;
}

bool SampoInstrInfo::reverseBranchCondition(
    SmallVectorImpl<MachineOperand> &Cond) const {
  if (Cond.size() != 1)
    return true;

  unsigned Opc = Cond[0].getImm();
  unsigned NewOpc;

  switch (Opc) {
  default:
    return true;
  case Sampo::BEQ:  NewOpc = Sampo::BNE;  break;
  case Sampo::BNE:  NewOpc = Sampo::BEQ;  break;
  case Sampo::BLT:  NewOpc = Sampo::BGE;  break;
  case Sampo::BGE:  NewOpc = Sampo::BLT;  break;
  case Sampo::BLTU: NewOpc = Sampo::BGEU; break;
  case Sampo::BGEU: NewOpc = Sampo::BLTU; break;
  case Sampo::BMI:  NewOpc = Sampo::BPL;  break;
  case Sampo::BPL:  NewOpc = Sampo::BMI;  break;
  case Sampo::BVS:  NewOpc = Sampo::BVC;  break;
  case Sampo::BVC:  NewOpc = Sampo::BVS;  break;
  case Sampo::BCS:  NewOpc = Sampo::BCC;  break;
  case Sampo::BCC:  NewOpc = Sampo::BCS;  break;
  case Sampo::BGT:  NewOpc = Sampo::BLE;  break;
  case Sampo::BLE:  NewOpc = Sampo::BGT;  break;
  case Sampo::BHI:  NewOpc = Sampo::BLS;  break;
  case Sampo::BLS:  NewOpc = Sampo::BHI;  break;
  }

  Cond[0].setImm(NewOpc);
  return false;
}

unsigned SampoInstrInfo::getInstSizeInBytes(const MachineInstr &MI) const {
  unsigned Opc = MI.getOpcode();
  const MCInstrDesc &Desc = MI.getDesc();

  // If the instruction has a defined size, use it
  unsigned Size = Desc.getSize();
  if (Size)
    return Size;

  // Handle inline assembly
  if (Opc == TargetOpcode::INLINEASM || Opc == TargetOpcode::INLINEASM_BR) {
    const MachineFunction *MF = MI.getParent()->getParent();
    const char *AsmStr = MI.getOperand(0).getSymbolName();
    return getInlineAsmLength(AsmStr, *MF->getTarget().getMCAsmInfo());
  }

  // Pseudos that don't emit code
  if (MI.isMetaInstruction())
    return 0;

  // Default: assume 2 bytes (most instructions are 16-bit)
  return 2;
}

bool SampoInstrInfo::isBranchOffsetInRange(unsigned BranchOpc,
                                           int64_t BrOffset) const {
  switch (BranchOpc) {
  default:
    llvm_unreachable("Unknown branch opcode");
  case Sampo::J:
    // J uses 12-bit signed offset, scaled by 2 (word-aligned)
    // Range: -4096 to +4094 bytes
    return isInt<12>(BrOffset / 2);
  case Sampo::JX:
  case Sampo::JALX:
  case Sampo::PseudoJX:
    // Extended jumps can reach any 16-bit address
    return true;
  case Sampo::BEQ:
  case Sampo::BNE:
  case Sampo::BLT:
  case Sampo::BGE:
  case Sampo::BLTU:
  case Sampo::BGEU:
  case Sampo::BMI:
  case Sampo::BPL:
  case Sampo::BVS:
  case Sampo::BVC:
  case Sampo::BCS:
  case Sampo::BCC:
  case Sampo::BGT:
  case Sampo::BLE:
  case Sampo::BHI:
  case Sampo::BLS:
    // Conditional branches use 8-bit signed offset, scaled by 2
    // Range: -256 to +254 bytes
    return isInt<8>(BrOffset / 2);
  }
}

void SampoInstrInfo::insertIndirectBranch(MachineBasicBlock &MBB,
                                          MachineBasicBlock &NewDestBB,
                                          MachineBasicBlock &RestoreBB,
                                          const DebugLoc &DL, int64_t BrOffset,
                                          RegScavenger *RS) const {
  // For branches that are out of range, we need to use an indirect jump.
  // Use PseudoJX which will be expanded to JX during code emission.
  // JX can jump to any 16-bit absolute address.
  BuildMI(&MBB, DL, get(Sampo::PseudoJX)).addMBB(&NewDestBB);
}

MachineBasicBlock *
SampoInstrInfo::getBranchDestBlock(const MachineInstr &MI) const {
  // Return the destination basic block for branch instructions.
  // For Sampo, the branch target is always the first operand (for J)
  // or the last operand (for conditional branches).
  switch (MI.getOpcode()) {
  default:
    llvm_unreachable("Unexpected branch instruction");
  case Sampo::J:
  case Sampo::JX:
  case Sampo::PseudoJX:
  case Sampo::BEQ:
  case Sampo::BNE:
  case Sampo::BLT:
  case Sampo::BGE:
  case Sampo::BLTU:
  case Sampo::BGEU:
  case Sampo::BMI:
  case Sampo::BPL:
  case Sampo::BVS:
  case Sampo::BVC:
  case Sampo::BCS:
  case Sampo::BCC:
  case Sampo::BGT:
  case Sampo::BLE:
  case Sampo::BHI:
  case Sampo::BLS:
    // All branch instructions have the MBB as operand 0
    return MI.getOperand(0).getMBB();
  }
}
