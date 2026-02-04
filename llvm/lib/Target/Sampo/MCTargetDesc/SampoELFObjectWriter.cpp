//===-- SampoELFObjectWriter.cpp - Sampo ELF Object Writer ----------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements the Sampo ELF object writer.
//
//===----------------------------------------------------------------------===//

#include "SampoMCTargetDesc.h"
#include "llvm/MC/MCELFObjectWriter.h"
#include "llvm/MC/MCValue.h"
#include "llvm/Support/ErrorHandling.h"

using namespace llvm;

namespace {

class SampoELFObjectWriter : public MCELFObjectTargetWriter {
public:
  SampoELFObjectWriter()
      : MCELFObjectTargetWriter(/*Is64Bit=*/false, /*OSABI=*/0,
                                /*EMachine=*/0x5A50, // Custom EM_SAMPO
                                /*HasRelocationAddend=*/false) {}

  unsigned getRelocType(const MCFixup &Fixup, const MCValue &Target,
                        bool IsPCRel) const override {
    // TODO: Implement proper relocation types
    return 0;
  }
};

} // end anonymous namespace

std::unique_ptr<MCObjectTargetWriter> llvm::createSampoELFObjectWriter() {
  return std::make_unique<SampoELFObjectWriter>();
}
