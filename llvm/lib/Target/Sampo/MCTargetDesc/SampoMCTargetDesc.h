//===-- SampoMCTargetDesc.h - Sampo Target Descriptions ---------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file provides Sampo specific target descriptions.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_SAMPO_MCTARGETDESC_SAMPOMCTARGETDESC_H
#define LLVM_LIB_TARGET_SAMPO_MCTARGETDESC_SAMPOMCTARGETDESC_H

#include "llvm/MC/MCInstrDesc.h"
#include <memory>

namespace llvm {

namespace SampoOp {
enum OperandType : unsigned {
  OPERAND_FIRST_SAMPO_IMM = MCOI::OPERAND_FIRST_TARGET,
  OPERAND_UIMM4 = OPERAND_FIRST_SAMPO_IMM,
  OPERAND_SIMM4,
  OPERAND_UIMM8,
  OPERAND_SIMM8,
  OPERAND_PCREL12,
  OPERAND_PCREL8,
  OPERAND_IMM16,
  OPERAND_ADDR16,
  OPERAND_PORT4,
  OPERAND_PORT8,
  OPERAND_LAST_SAMPO_IMM = OPERAND_PORT8,
};
} // namespace SampoOp

class MCAsmBackend;
class MCCodeEmitter;
class MCContext;
class MCInstrInfo;
class MCObjectTargetWriter;
class MCRegisterInfo;
class MCSubtargetInfo;
class MCTargetOptions;
class Target;

std::unique_ptr<MCObjectTargetWriter> createSampoELFObjectWriter();

MCAsmBackend *createSampoAsmBackend(const Target &T, const MCSubtargetInfo &STI,
                                    const MCRegisterInfo &MRI,
                                    const MCTargetOptions &Options);

MCCodeEmitter *createSampoMCCodeEmitter(const MCInstrInfo &MCII,
                                        MCContext &Ctx);

} // namespace llvm

// Defines symbolic names for Sampo registers.
#define GET_REGINFO_ENUM
#include "SampoGenRegisterInfo.inc"

// Defines symbolic names for Sampo instructions.
#define GET_INSTRINFO_ENUM
#define GET_INSTRINFO_MC_HELPER_DECLS
#include "SampoGenInstrInfo.inc"

#define GET_SUBTARGETINFO_ENUM
#include "SampoGenSubtargetInfo.inc"

#endif // LLVM_LIB_TARGET_SAMPO_MCTARGETDESC_SAMPOMCTARGETDESC_H
