//===-- SampoTargetInfo.cpp - Sampo Target Info ---------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "TargetInfo/SampoTargetInfo.h"
#include "llvm/MC/TargetRegistry.h"

using namespace llvm;

Target &llvm::getTheSampoTarget() {
  static Target TheSampoTarget;
  return TheSampoTarget;
}

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeSampoTargetInfo() {
  RegisterTarget<Triple::UnknownArch, /*HasJIT=*/false> X(
      getTheSampoTarget(), "sampo", "Sampo 16-bit RISC CPU", "Sampo");
}
