//===-- SampoSubtarget.cpp - Sampo Subtarget Information ------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements the Sampo specific subclass of TargetSubtargetInfo.
//
//===----------------------------------------------------------------------===//

#include "SampoSubtarget.h"
#include "Sampo.h"
#include "SampoCallLowering.h"
#include "SampoLegalizerInfo.h"
#include "SampoRegisterBankInfo.h"
#include "SampoTargetMachine.h"
#include "llvm/MC/TargetRegistry.h"

using namespace llvm;

#define DEBUG_TYPE "sampo-subtarget"

#define GET_SUBTARGETINFO_TARGET_DESC
#define GET_SUBTARGETINFO_CTOR
#include "SampoGenSubtargetInfo.inc"

SampoSubtarget::SampoSubtarget(const Triple &TT, StringRef CPU, StringRef FS,
                               const SampoTargetMachine &TM)
    : SampoGenSubtargetInfo(TT, CPU, /*TuneCPU=*/CPU, FS), FrameLowering(*this),
      InstrInfo(*this), RegInfo(*this), TLInfo(TM, *this) {
  initializeSubtargetDependencies(CPU, FS);

  // Initialize GlobalISel components
  CallLoweringInfo = std::make_unique<SampoCallLowering>(*getTargetLowering());
  Legalizer = std::make_unique<SampoLegalizerInfo>(*this);
  auto *RBI = new SampoRegisterBankInfo(*getRegisterInfo());
  RegBankInfo.reset(RBI);
  InstSelector.reset(createSampoInstructionSelector(TM, *this, *RBI));
}

SampoSubtarget &SampoSubtarget::initializeSubtargetDependencies(StringRef CPU,
                                                                 StringRef FS) {
  // Default CPU is "sampo"
  if (CPU.empty())
    CPU = "sampo";

  // Parse features
  ParseSubtargetFeatures(CPU, /*TuneCPU=*/CPU, FS);

  return *this;
}

const CallLowering *SampoSubtarget::getCallLowering() const {
  return CallLoweringInfo.get();
}

const LegalizerInfo *SampoSubtarget::getLegalizerInfo() const {
  return Legalizer.get();
}

const RegisterBankInfo *SampoSubtarget::getRegBankInfo() const {
  return RegBankInfo.get();
}

InstructionSelector *SampoSubtarget::getInstructionSelector() const {
  return InstSelector.get();
}
