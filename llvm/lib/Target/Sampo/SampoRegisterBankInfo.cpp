//===-- SampoRegisterBankInfo.cpp - Sampo Register Bank Info -------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements the targeting of the RegisterBankInfo class for Sampo.
//
//===----------------------------------------------------------------------===//

#include "SampoRegisterBankInfo.h"
#include "MCTargetDesc/SampoMCTargetDesc.h"
#include "SampoRegisterInfo.h"
#include "llvm/CodeGen/GlobalISel/MachineIRBuilder.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/RegisterBank.h"
#include "llvm/CodeGen/TargetOpcodes.h"
#include "llvm/CodeGen/TargetRegisterInfo.h"

#define GET_TARGET_REGBANK_IMPL
#include "SampoGenRegisterBank.inc"

using namespace llvm;

// Use getValueMapping dynamically for all sizes, similar to Z80's approach
// This allows flexible mapping of any size to the register bank

SampoRegisterBankInfo::SampoRegisterBankInfo(const SampoRegisterInfo &TRI)
    : SampoGenRegisterBankInfo() {}

const RegisterBankInfo::InstructionMapping &
SampoRegisterBankInfo::getInstrMapping(const MachineInstr &MI) const {
  // Always provide our own mapping so that applyMappingImpl is called
  // Don't use getInstrMappingImpl because it returns DefaultMappingID
  // which bypasses applyMappingImpl

  const MachineFunction &MF = *MI.getParent()->getParent();
  const MachineRegisterInfo &MRI = MF.getRegInfo();

  // For copy-like instructions, LLVM expects NumOperands = 1
  if (MI.isCopyLike()) {
    const MachineOperand &DstOp = MI.getOperand(0);
    if (!DstOp.isReg())
      return getInvalidInstructionMapping();

    Register DstReg = DstOp.getReg();
    unsigned Size = 16;  // Default size

    if (DstReg.isPhysical()) {
      const TargetRegisterInfo *TRI = MF.getSubtarget().getRegisterInfo();
      const TargetRegisterClass *RC = TRI->getMinimalPhysRegClass(DstReg);
      Size = TRI->getRegSizeInBits(*RC);
    } else {
      LLT Ty = MRI.getType(DstReg);
      if (Ty.isValid()) {
        if (Ty.isPointer())
          Size = 16;
        else if (Ty.getSizeInBits() == 1)
          Size = 16;  // s1 stored in 16-bit GPR on Sampo
        else
          Size = Ty.getSizeInBits();
      }
    }

    SmallVector<const ValueMapping *, 1> ValMappings(1);
    ValMappings[0] = &getValueMapping(0, Size, Sampo::GPRRegBank);
    return getInstructionMapping(/*ID=*/1, /*Cost=*/1,
                                 getOperandsMapping(ValMappings), 1);
  }

  // For PHI instructions, only the destination operand is mapped
  if (MI.isPHI()) {
    const MachineOperand &DstOp = MI.getOperand(0);
    if (!DstOp.isReg())
      return getInvalidInstructionMapping();

    Register DstReg = DstOp.getReg();
    unsigned Size = 16;

    if (DstReg.isVirtual()) {
      LLT Ty = MRI.getType(DstReg);
      if (Ty.isValid()) {
        if (Ty.isPointer())
          Size = 16;
        else if (Ty.getSizeInBits() == 1)
          Size = 16;
        else
          Size = Ty.getSizeInBits();
      }
    }

    SmallVector<const ValueMapping *, 1> ValMappings(1);
    ValMappings[0] = &getValueMapping(0, Size, Sampo::GPRRegBank);
    return getInstructionMapping(/*ID=*/1, /*Cost=*/1,
                                 getOperandsMapping(ValMappings), 1);
  }

  // For all other instructions, map each register operand dynamically
  unsigned NumOperands = MI.getNumOperands();
  SmallVector<const ValueMapping *, 8> ValMappings(NumOperands);

  for (unsigned Idx = 0; Idx < NumOperands; ++Idx) {
    const MachineOperand &MO = MI.getOperand(Idx);
    if (!MO.isReg())
      continue;
    Register Reg = MO.getReg();
    if (!Reg)
      continue;

    // For physical registers, get size from register class
    if (Reg.isPhysical()) {
      const TargetRegisterInfo *TRI = MF.getSubtarget().getRegisterInfo();
      const TargetRegisterClass *RC = TRI->getMinimalPhysRegClass(Reg);
      unsigned Size = TRI->getRegSizeInBits(*RC);
      ValMappings[Idx] = &getValueMapping(0, Size, Sampo::GPRRegBank);
      continue;
    }

    LLT Ty = MRI.getType(Reg);
    if (!Ty.isValid())
      continue;

    unsigned Size = Ty.getSizeInBits();
    // s1 types are stored in 16-bit registers on Sampo
    if (Size == 1)
      Size = 16;
    // Pointer types are 16-bit on Sampo
    if (Ty.isPointer())
      Size = 16;

    ValMappings[Idx] = &getValueMapping(0, Size, Sampo::GPRRegBank);
  }

  return getInstructionMapping(/*ID=*/1, /*Cost=*/1,
                               getOperandsMapping(ValMappings), NumOperands);
}

// NOTE: Multi-word register classes (Fakei32, Fakei64, Fakei128) are now allocatable.
// They use a placeholder register for tracking purposes.
// We set appropriate register classes for all types here.

void SampoRegisterBankInfo::applyMappingImpl(
    MachineIRBuilder &Builder, const OperandsMapper &OpdMapper) const {
  MachineInstr &MI = OpdMapper.getMI();
  MachineRegisterInfo &MRI = OpdMapper.getMRI();

  // For each operand, set the register class based on LLT type size
  for (unsigned Idx = 0, NumOps = MI.getNumOperands(); Idx < NumOps; ++Idx) {
    MachineOperand &MO = MI.getOperand(Idx);
    if (!MO.isReg())
      continue;

    Register Reg = MO.getReg();
    if (!Reg || Reg.isPhysical())
      continue;

    LLT Ty = MRI.getType(Reg);
    if (!Ty.isValid())
      continue;

    unsigned SizeInBits = Ty.getSizeInBits();
    // Pointers are 16-bit on Sampo
    if (Ty.isPointer())
      SizeInBits = 16;

    // Set appropriate register class based on size
    if (SizeInBits <= 16) {
      MRI.setRegClass(Reg, &Sampo::GPRRegClass);
    } else if (SizeInBits <= 32) {
      MRI.setRegClass(Reg, &Sampo::Fakei32RegClass);
    } else if (SizeInBits <= 64) {
      MRI.setRegClass(Reg, &Sampo::Fakei64RegClass);
    } else {
      MRI.setRegClass(Reg, &Sampo::Fakei128RegClass);
    }
  }
}

const RegisterBank &
SampoRegisterBankInfo::getRegBankFromRegClass(const TargetRegisterClass &RC,
                                              LLT Ty) const {
  return Sampo::GPRRegBank;
}
