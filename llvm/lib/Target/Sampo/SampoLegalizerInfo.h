//===-- SampoLegalizerInfo.h - Sampo Legalizer Info -------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file declares the targeting of the Machinelegalizer class for Sampo.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_SAMPO_SAMPOLEGALIZERINFO_H
#define LLVM_LIB_TARGET_SAMPO_SAMPOLEGALIZERINFO_H

#include "llvm/CodeGen/GlobalISel/LegalizerInfo.h"

namespace llvm {

class SampoSubtarget;

class SampoLegalizerInfo : public LegalizerInfo {
public:
  SampoLegalizerInfo(const SampoSubtarget &ST);

  bool legalizeCustom(LegalizerHelper &Helper, MachineInstr &MI,
                      LostDebugLocObserver &LocObserver) const override;
};

} // namespace llvm

#endif // LLVM_LIB_TARGET_SAMPO_SAMPOLEGALIZERINFO_H
