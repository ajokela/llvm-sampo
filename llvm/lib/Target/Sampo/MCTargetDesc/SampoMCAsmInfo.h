//===-- SampoMCAsmInfo.h - Sampo Asm Info -----------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file contains the declaration of the SampoMCAsmInfo class.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_SAMPO_MCTARGETDESC_SAMPOMCASMINFO_H
#define LLVM_LIB_TARGET_SAMPO_MCTARGETDESC_SAMPOMCASMINFO_H

#include "llvm/MC/MCAsmInfoELF.h"

namespace llvm {

class Triple;

class SampoMCAsmInfo : public MCAsmInfoELF {
public:
  explicit SampoMCAsmInfo(const Triple &TT);
};

} // namespace llvm

#endif // LLVM_LIB_TARGET_SAMPO_MCTARGETDESC_SAMPOMCASMINFO_H
