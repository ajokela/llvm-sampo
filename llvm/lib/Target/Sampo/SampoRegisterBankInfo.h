//===-- SampoRegisterBankInfo.h - Sampo Register Bank Info ------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file declares the targeting of the RegisterBankInfo class for Sampo.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_SAMPO_SAMPOREGISTERBANKINFO_H
#define LLVM_LIB_TARGET_SAMPO_SAMPOREGISTERBANKINFO_H

#include "llvm/CodeGen/RegisterBankInfo.h"

#define GET_REGBANK_DECLARATIONS
#include "SampoGenRegisterBank.inc"

namespace llvm {

class MachineIRBuilder;

class SampoRegisterInfo;

class SampoGenRegisterBankInfo : public RegisterBankInfo {
#define GET_TARGET_REGBANK_CLASS
#include "SampoGenRegisterBank.inc"
};

class SampoRegisterBankInfo final : public SampoGenRegisterBankInfo {
public:
  SampoRegisterBankInfo(const SampoRegisterInfo &TRI);

  const InstructionMapping &
  getInstrMapping(const MachineInstr &MI) const override;

  void applyMappingImpl(MachineIRBuilder &Builder,
                        const OperandsMapper &OpdMapper) const override;

  const RegisterBank &getRegBankFromRegClass(const TargetRegisterClass &RC,
                                             LLT Ty) const override;
};

} // namespace llvm

#endif // LLVM_LIB_TARGET_SAMPO_SAMPOREGISTERBANKINFO_H
