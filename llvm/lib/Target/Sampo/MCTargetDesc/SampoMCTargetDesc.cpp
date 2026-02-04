//===-- SampoMCTargetDesc.cpp - Sampo Target Descriptions -----------------===//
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

#include "SampoMCTargetDesc.h"
#include "SampoInstPrinter.h"
#include "SampoMCAsmInfo.h"
#include "TargetInfo/SampoTargetInfo.h"
#include "llvm/MC/MCInstrInfo.h"
#include "llvm/MC/MCRegisterInfo.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/TargetRegistry.h"

using namespace llvm;

#define GET_INSTRINFO_MC_DESC
#define GET_INSTRINFO_MC_HELPER_DEFS
#include "SampoGenInstrInfo.inc"

#define GET_REGINFO_MC_DESC
#include "SampoGenRegisterInfo.inc"

#define GET_SUBTARGETINFO_MC_DESC
#include "SampoGenSubtargetInfo.inc"

static MCInstrInfo *createSampoMCInstrInfo() {
  MCInstrInfo *X = new MCInstrInfo();
  InitSampoMCInstrInfo(X);
  return X;
}

static MCRegisterInfo *createSampoMCRegisterInfo(const Triple &TT) {
  MCRegisterInfo *X = new MCRegisterInfo();
  InitSampoMCRegisterInfo(X, Sampo::R1);
  return X;
}

static MCSubtargetInfo *createSampoMCSubtargetInfo(const Triple &TT,
                                                   StringRef CPU,
                                                   StringRef FS) {
  if (CPU.empty())
    CPU = "sampo";
  return createSampoMCSubtargetInfoImpl(TT, CPU, /*TuneCPU=*/CPU, FS);
}

static MCInstPrinter *createSampoMCInstPrinter(const Triple &T,
                                               unsigned SyntaxVariant,
                                               const MCAsmInfo &MAI,
                                               const MCInstrInfo &MII,
                                               const MCRegisterInfo &MRI) {
  return new SampoInstPrinter(MAI, MII, MRI);
}

static MCAsmInfo *createSampoMCAsmInfo(const MCRegisterInfo &MRI,
                                       const Triple &TT,
                                       const MCTargetOptions &Options) {
  return new SampoMCAsmInfo(TT);
}

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeSampoTargetMC() {
  Target &T = getTheSampoTarget();

  // Register the MC asm info.
  TargetRegistry::RegisterMCAsmInfo(T, createSampoMCAsmInfo);

  // Register the MC instruction info.
  TargetRegistry::RegisterMCInstrInfo(T, createSampoMCInstrInfo);

  // Register the MC register info.
  TargetRegistry::RegisterMCRegInfo(T, createSampoMCRegisterInfo);

  // Register the MC subtarget info.
  TargetRegistry::RegisterMCSubtargetInfo(T, createSampoMCSubtargetInfo);

  // Register the MCInstPrinter.
  TargetRegistry::RegisterMCInstPrinter(T, createSampoMCInstPrinter);

  // Register the MC code emitter.
  TargetRegistry::RegisterMCCodeEmitter(T, createSampoMCCodeEmitter);

  // Register the asm backend.
  TargetRegistry::RegisterMCAsmBackend(T, createSampoAsmBackend);
}
