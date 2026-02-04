//===-- SampoTargetMachine.cpp - Define TargetMachine for Sampo -----------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file defines the Sampo specific subclass of TargetMachine.
//
//===----------------------------------------------------------------------===//

#include "SampoTargetMachine.h"
#include "Sampo.h"
#include "SampoMachineFunctionInfo.h"
#include "SampoTargetObjectFile.h"
#include "SampoTargetTransformInfo.h"
#include "TargetInfo/SampoTargetInfo.h"
#include "llvm/CodeGen/CodeGenTargetMachineImpl.h"
#include "llvm/CodeGen/GlobalISel/CSEInfo.h"
#include "llvm/CodeGen/GlobalISel/IRTranslator.h"
#include "llvm/CodeGen/GlobalISel/InstructionSelect.h"
#include "llvm/CodeGen/GlobalISel/Legalizer.h"
#include "llvm/CodeGen/GlobalISel/Localizer.h"
#include "llvm/CodeGen/GlobalISel/RegBankSelect.h"
#include "llvm/CodeGen/Passes.h"
#include "llvm/CodeGen/TargetPassConfig.h"
#include "llvm/IR/LegacyPassManager.h"
#include "llvm/IR/Module.h"
#include "llvm/InitializePasses.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/CodeGen.h"

using namespace llvm;

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeSampoTarget() {
  // Register the target.
  RegisterTargetMachine<SampoTargetMachine> X(getTheSampoTarget());

  PassRegistry &PR = *PassRegistry::getPassRegistry();
  initializeGlobalISel(PR);
}

// Sampo data layout:
// e = little endian
// m:e = ELF mangling
// p:16:16 = 16-bit pointers with 16-bit alignment
// i8:8 = 8-bit integers with 8-bit alignment
// i16:16 = 16-bit integers with 16-bit alignment
// i32:16 = 32-bit integers with 16-bit alignment (split across registers)
// n16 = native integer width is 16 bits
// S16 = stack is 16-bit aligned
static const char *SampoDataLayout = "e-m:e-p:16:16-i8:8-i16:16-i32:16-n16-S16";

/// Processes a CPU name.
static StringRef getCPU(StringRef CPU) {
  return (CPU.empty() || CPU == "generic") ? "sampo" : CPU;
}

static Reloc::Model getEffectiveRelocModel(std::optional<Reloc::Model> RM) {
  return RM ? *RM : Reloc::Static;
}

SampoTargetMachine::SampoTargetMachine(const Target &T, const Triple &TT,
                                       StringRef CPU, StringRef FS,
                                       const TargetOptions &Options,
                                       std::optional<Reloc::Model> RM,
                                       std::optional<CodeModel::Model> CM,
                                       CodeGenOptLevel OL, bool JIT)
    : CodeGenTargetMachineImpl(T, SampoDataLayout, TT, getCPU(CPU), FS, Options,
                               getEffectiveRelocModel(RM),
                               getEffectiveCodeModel(CM, CodeModel::Small), OL),
      TLOF(std::make_unique<SampoTargetObjectFile>()),
      SubTarget(TT, getCPU(CPU).str(), FS.str(), *this) {
  initAsmInfo();

  // Enable GlobalISel
  setGlobalISel(true);
  setGlobalISelAbort(GlobalISelAbortMode::Enable);
}

const SampoSubtarget *
SampoTargetMachine::getSubtargetImpl(const Function &F) const {
  Attribute CPUAttr = F.getFnAttribute("target-cpu");
  Attribute FSAttr = F.getFnAttribute("target-features");

  auto CPU = CPUAttr.isValid() ? CPUAttr.getValueAsString().str() : TargetCPU;
  auto FS = FSAttr.isValid() ? FSAttr.getValueAsString().str() : TargetFS;

  auto &I = SubtargetMap[CPU + FS];
  if (!I) {
    resetTargetOptions(F);
    I = std::make_unique<SampoSubtarget>(TargetTriple, CPU, FS, *this);
  }
  return I.get();
}

TargetTransformInfo
SampoTargetMachine::getTargetTransformInfo(const Function &F) const {
  return TargetTransformInfo(std::make_unique<SampoTTIImpl>(this, F));
}

MachineFunctionInfo *SampoTargetMachine::createMachineFunctionInfo(
    BumpPtrAllocator &Allocator, const Function &F,
    const TargetSubtargetInfo *STI) const {
  return SampoFunctionInfo::create<SampoFunctionInfo>(
      Allocator, F, static_cast<const SampoSubtarget *>(STI));
}

//===----------------------------------------------------------------------===//
// Pass Pipeline Configuration
//===----------------------------------------------------------------------===//

namespace {

class SampoPassConfig : public TargetPassConfig {
public:
  SampoPassConfig(SampoTargetMachine &TM, PassManagerBase &PM)
      : TargetPassConfig(TM, PM) {}

  SampoTargetMachine &getSampoTargetMachine() const {
    return getTM<SampoTargetMachine>();
  }

  void addIRPasses() override;
  bool addIRTranslator() override;
  void addPreLegalizeMachineIR() override;
  bool addLegalizeMachineIR() override;
  void addPreRegBankSelect() override;
  bool addRegBankSelect() override;
  void addPreGlobalInstructionSelect() override;
  bool addGlobalInstructionSelect() override;

  void addPreEmitPass() override;

  std::unique_ptr<CSEConfigBase> getCSEConfig() const override;

  // Use basic register allocator instead of greedy for Sampo.
  // The greedy allocator has issues with spilling the fake register classes
  // used for multi-word values (32/64/128-bit types on 16-bit architecture).
  FunctionPass *createTargetRegisterAllocator(bool Optimized) override;
};

} // namespace

TargetPassConfig *SampoTargetMachine::createPassConfig(PassManagerBase &PM) {
  return new SampoPassConfig(*this, PM);
}

void SampoPassConfig::addIRPasses() {
  TargetPassConfig::addIRPasses();
}

bool SampoPassConfig::addIRTranslator() {
  addPass(new IRTranslator(getOptLevel()));
  return false;
}

void SampoPassConfig::addPreLegalizeMachineIR() {
  // Could add pre-legalizer combiner here
}

bool SampoPassConfig::addLegalizeMachineIR() {
  addPass(new Legalizer());
  return false;
}

void SampoPassConfig::addPreRegBankSelect() {
  // Could add post-legalizer combiner here
}

bool SampoPassConfig::addRegBankSelect() {
  addPass(new RegBankSelect());
  return false;
}

void SampoPassConfig::addPreGlobalInstructionSelect() {
  addPass(new Localizer());
}

bool SampoPassConfig::addGlobalInstructionSelect() {
  addPass(new InstructionSelect());
  return false;
}

void SampoPassConfig::addPreEmitPass() {
  addPass(&BranchRelaxationPassID);
}

std::unique_ptr<CSEConfigBase> SampoPassConfig::getCSEConfig() const {
  if (TM->getOptLevel() == CodeGenOptLevel::None)
    return std::make_unique<CSEConfigConstantOnly>();
  return std::make_unique<CSEConfigFull>();
}

FunctionPass *SampoPassConfig::createTargetRegisterAllocator(bool Optimized) {
  // Use the basic register allocator for Sampo.
  // The greedy allocator has issues with spilling the fake register classes
  // used for multi-word values (32/64/128-bit types on 16-bit architecture).
  // The basic allocator handles these cases correctly by spilling all live
  // ranges that don't fit into physical registers.
  return createBasicRegisterAllocator();
}
