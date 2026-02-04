//===-- Sampo.h - Top-level interface for Sampo -----------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file contains the entry points for global functions defined in the
// LLVM Sampo back-end.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_SAMPO_SAMPO_H
#define LLVM_LIB_TARGET_SAMPO_SAMPO_H

#include "MCTargetDesc/SampoMCTargetDesc.h"
#include "llvm/Target/TargetMachine.h"

namespace llvm {

class SampoTargetMachine;
class SampoSubtarget;
class SampoRegisterBankInfo;
class FunctionPass;
class PassRegistry;
class InstructionSelector;

// GlobalISel support
FunctionPass *createSampoPreLegalizerCombiner();
FunctionPass *createSampoPostLegalizerCombiner();

// GlobalISel instruction selector
InstructionSelector *
createSampoInstructionSelector(const SampoTargetMachine &TM,
                               const SampoSubtarget &STI,
                               const SampoRegisterBankInfo &RBI);

// Pass initialization
void initializeSampoPreLegalizerCombinerPass(PassRegistry &);
void initializeSampoPostLegalizerCombinerPass(PassRegistry &);

} // namespace llvm

#endif // LLVM_LIB_TARGET_SAMPO_SAMPO_H
