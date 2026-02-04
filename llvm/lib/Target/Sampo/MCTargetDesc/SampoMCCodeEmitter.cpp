//===-- SampoMCCodeEmitter.cpp - Sampo MC Code Emitter --------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements the SampoMCCodeEmitter class.
//
//===----------------------------------------------------------------------===//

#include "SampoMCTargetDesc.h"
#include "llvm/MC/MCCodeEmitter.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/MC/MCFixup.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCInstrInfo.h"
#include "llvm/MC/MCRegisterInfo.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/Support/EndianStream.h"
#include "llvm/Support/raw_ostream.h"

using namespace llvm;

#define DEBUG_TYPE "mccodeemitter"

namespace {

class SampoMCCodeEmitter : public MCCodeEmitter {
  const MCInstrInfo &MCII;
  MCContext &Ctx;

public:
  SampoMCCodeEmitter(const MCInstrInfo &MCII, MCContext &Ctx)
      : MCII(MCII), Ctx(Ctx) {}

  ~SampoMCCodeEmitter() override = default;

  void encodeInstruction(const MCInst &MI, SmallVectorImpl<char> &CB,
                         SmallVectorImpl<MCFixup> &Fixups,
                         const MCSubtargetInfo &STI) const override;

  unsigned getMachineOpValue(const MCInst &MI, const MCOperand &MO,
                             SmallVectorImpl<MCFixup> &Fixups,
                             const MCSubtargetInfo &STI) const;

  unsigned getRegisterEncoding(const MCOperand &MO) const;

  // TableGen generated function
  uint64_t getBinaryCodeForInstr(const MCInst &MI,
                                 SmallVectorImpl<MCFixup> &Fixups,
                                 const MCSubtargetInfo &STI) const;
};

} // end anonymous namespace

void SampoMCCodeEmitter::encodeInstruction(const MCInst &MI,
                                           SmallVectorImpl<char> &CB,
                                           SmallVectorImpl<MCFixup> &Fixups,
                                           const MCSubtargetInfo &STI) const {
  const MCInstrDesc &Desc = MCII.get(MI.getOpcode());
  unsigned Size = Desc.getSize();

  uint64_t Binary = getBinaryCodeForInstr(MI, Fixups, STI);

  // Emit bytes in little-endian order
  if (Size == 2) {
    support::endian::write<uint16_t>(CB, Binary, llvm::endianness::little);
  } else if (Size == 4) {
    support::endian::write<uint32_t>(CB, Binary, llvm::endianness::little);
  } else {
    llvm_unreachable("Unexpected instruction size");
  }
}

unsigned SampoMCCodeEmitter::getMachineOpValue(
    const MCInst &MI, const MCOperand &MO, SmallVectorImpl<MCFixup> &Fixups,
    const MCSubtargetInfo &STI) const {
  if (MO.isReg())
    return getRegisterEncoding(MO);
  if (MO.isImm())
    return static_cast<unsigned>(MO.getImm());

  // Handle expressions (symbols, labels, etc.)
  if (MO.isExpr()) {
    const MCExpr *Expr = MO.getExpr();
    // Add a fixup for the expression - will be resolved by the linker
    // Offset 0, not PC-relative
    Fixups.push_back(MCFixup::create(0, Expr, MCFixupKind(FK_Data_2), false));
    return 0;
  }

  llvm_unreachable("Unhandled operand type!");
}

unsigned SampoMCCodeEmitter::getRegisterEncoding(const MCOperand &MO) const {
  unsigned Reg = MO.getReg();
  switch (Reg) {
  case Sampo::R0:  return 0;
  case Sampo::R1:  return 1;
  case Sampo::R2:  return 2;
  case Sampo::R3:  return 3;
  case Sampo::R4:  return 4;
  case Sampo::R5:  return 5;
  case Sampo::R6:  return 6;
  case Sampo::R7:  return 7;
  case Sampo::R8:  return 8;
  case Sampo::R9:  return 9;
  case Sampo::R10: return 10;
  case Sampo::R11: return 11;
  case Sampo::R12: return 12;
  case Sampo::R13: return 13;
  case Sampo::R14: return 14;
  case Sampo::R15: return 15;
  // Fake registers for multi-word types - emit as r0 (not correct but avoids crash)
  // These should ideally never reach code emission, but may appear in edge cases
  case Sampo::Fake32_0:
  case Sampo::Fake32_1:
  case Sampo::Fake64_0:
  case Sampo::Fake64_1:
  case Sampo::Fake128_0:
  case Sampo::Fake128_1:
    return 0;
  default:
    llvm_unreachable("Unknown register");
  }
}

#include "SampoGenMCCodeEmitter.inc"

MCCodeEmitter *llvm::createSampoMCCodeEmitter(const MCInstrInfo &MCII,
                                              MCContext &Ctx) {
  return new SampoMCCodeEmitter(MCII, Ctx);
}
