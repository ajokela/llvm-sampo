//===-- SampoAsmPrinter.cpp - Sampo LLVM assembly writer ------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file contains a printer that converts from our internal representation
// of machine-dependent LLVM code to the Sampo assembly language.
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/SampoInstPrinter.h"
#include "MCTargetDesc/SampoMCTargetDesc.h"
#include "SampoMCInstLower.h"
#include "TargetInfo/SampoTargetInfo.h"
#include "llvm/CodeGen/AsmPrinter.h"
#include "llvm/CodeGen/MachineInstr.h"
#include "llvm/CodeGen/MachineModuleInfo.h"
#include "llvm/MC/MCAsmInfo.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/MCSymbol.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/raw_ostream.h"

using namespace llvm;

#define DEBUG_TYPE "asm-printer"

namespace {

class SampoAsmPrinter : public AsmPrinter {
public:
  SampoAsmPrinter(TargetMachine &TM, std::unique_ptr<MCStreamer> Streamer)
      : AsmPrinter(TM, std::move(Streamer), ID) {}

  StringRef getPassName() const override { return "Sampo Assembly Printer"; }

  void emitInstruction(const MachineInstr *MI) override;

  bool PrintAsmOperand(const MachineInstr *MI, unsigned OpNo,
                       const char *ExtraCode, raw_ostream &O) override;
  bool PrintAsmMemoryOperand(const MachineInstr *MI, unsigned OpNo,
                             const char *ExtraCode, raw_ostream &O) override;

  static char ID;
};

} // end anonymous namespace

void SampoAsmPrinter::emitInstruction(const MachineInstr *MI) {
  SampoMCInstLower MCInstLowering(OutContext, *this);
  MCInst TmpInst;

  // Handle pseudo instructions
  switch (MI->getOpcode()) {
  default:
    break;
  case Sampo::RET:
    // RET expands to JR R1 (return address register)
    TmpInst.setOpcode(Sampo::JR);
    TmpInst.addOperand(MCOperand::createReg(Sampo::R1));
    EmitToStreamer(*OutStreamer, TmpInst);
    return;
  case Sampo::PseudoJX:
    // PseudoJX expands to JX with the basic block address
    TmpInst.setOpcode(Sampo::JX);
    TmpInst.addOperand(MCInstLowering.LowerOperand(MI->getOperand(0)));
    EmitToStreamer(*OutStreamer, TmpInst);
    return;
  case Sampo::ADJCALLSTACKDOWN:
  case Sampo::ADJCALLSTACKUP:
    // These are just annotations, don't emit any code
    return;
  }

  // Regular instruction lowering
  MCInstLowering.Lower(MI, TmpInst);
  EmitToStreamer(*OutStreamer, TmpInst);
}

bool SampoAsmPrinter::PrintAsmOperand(const MachineInstr *MI, unsigned OpNo,
                                      const char *ExtraCode, raw_ostream &O) {
  if (ExtraCode && ExtraCode[0])
    return AsmPrinter::PrintAsmOperand(MI, OpNo, ExtraCode, O);

  const MachineOperand &MO = MI->getOperand(OpNo);
  switch (MO.getType()) {
  case MachineOperand::MO_Register:
    O << SampoInstPrinter::getRegisterName(MO.getReg());
    return false;
  case MachineOperand::MO_Immediate:
    O << MO.getImm();
    return false;
  default:
    return AsmPrinter::PrintAsmOperand(MI, OpNo, ExtraCode, O);
  }
}

bool SampoAsmPrinter::PrintAsmMemoryOperand(const MachineInstr *MI,
                                            unsigned OpNo,
                                            const char *ExtraCode,
                                            raw_ostream &O) {
  if (ExtraCode && ExtraCode[0])
    return true; // Unknown modifier

  const MachineOperand &Base = MI->getOperand(OpNo);
  const MachineOperand &Offset = MI->getOperand(OpNo + 1);

  O << Offset.getImm() << '(' << SampoInstPrinter::getRegisterName(Base.getReg()) << ')';
  return false;
}

char SampoAsmPrinter::ID = 0;

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeSampoAsmPrinter() {
  RegisterAsmPrinter<SampoAsmPrinter> X(getTheSampoTarget());
}
