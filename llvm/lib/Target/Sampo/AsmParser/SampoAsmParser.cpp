//===-- SampoAsmParser.cpp - Assembly Parser for Sampo --------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements the assembly parser for the Sampo 16-bit RISC CPU.
//
//===----------------------------------------------------------------------===//

#include "MCTargetDesc/SampoMCTargetDesc.h"
#include "TargetInfo/SampoTargetInfo.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/MC/MCAsmInfo.h"
#include "llvm/MC/MCInstrInfo.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCInstBuilder.h"
#include "llvm/MC/MCParser/MCAsmParser.h"
#include "llvm/MC/MCParser/MCAsmParserExtension.h"
#include "llvm/MC/MCParser/MCParsedAsmOperand.h"
#include "llvm/MC/MCParser/MCTargetAsmParser.h"
#include "llvm/MC/MCRegisterInfo.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/MCSymbol.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/SMLoc.h"
#include "llvm/Support/raw_ostream.h"
#include <algorithm>
#include <memory>

using namespace llvm;

#define DEBUG_TYPE "sampo-asm-parser"

namespace {

/// SampoOperand - Instances of this class represent a parsed Sampo
/// machine instruction operand.
class SampoOperand : public MCParsedAsmOperand {
public:
  enum KindTy {
    Token,
    Register,
    Immediate,
    Memory
  };

private:
  KindTy Kind;
  SMLoc StartLoc, EndLoc;

  struct TokOp {
    StringRef Data;
  };
  struct RegOp {
    unsigned RegNum;
  };
  struct ImmOp {
    const MCExpr *Val;
  };
  struct MemOp {
    unsigned BaseReg;
    const MCExpr *Offset;
  };

  union {
    TokOp Tok;
    RegOp Reg;
    ImmOp Imm;
    MemOp Mem;
  };

public:
  SampoOperand(KindTy K) : Kind(K) {}

  /// getStartLoc - Get the location of the first token of this operand.
  SMLoc getStartLoc() const override { return StartLoc; }
  /// getEndLoc - Get the location of the last token of this operand.
  SMLoc getEndLoc() const override { return EndLoc; }

  bool isToken() const override { return Kind == Token; }
  bool isImm() const override { return Kind == Immediate; }
  bool isReg() const override { return Kind == Register; }
  bool isMem() const override { return Kind == Memory; }

  StringRef getToken() const {
    assert(Kind == Token && "Invalid access!");
    return Tok.Data;
  }

  MCRegister getReg() const override {
    assert(Kind == Register && "Invalid access!");
    return Reg.RegNum;
  }

  const MCExpr *getImm() const {
    assert(Kind == Immediate && "Invalid access!");
    return Imm.Val;
  }

  unsigned getMemBase() const {
    assert(Kind == Memory && "Invalid access!");
    return Mem.BaseReg;
  }

  const MCExpr *getMemOffset() const {
    assert(Kind == Memory && "Invalid access!");
    return Mem.Offset;
  }

  /// Check if immediate is in range for 8-bit signed
  bool isSimm8() const {
    if (!isImm())
      return false;
    const MCConstantExpr *CE = dyn_cast<MCConstantExpr>(getImm());
    if (!CE)
      return true;  // Allow symbols
    int64_t Value = CE->getValue();
    return isInt<8>(Value);
  }

  bool isSImm8() const { return isSimm8(); }

  /// Check if immediate is in range for 4-bit signed
  bool isSImm4() const {
    if (!isImm())
      return false;
    const MCConstantExpr *CE = dyn_cast<MCConstantExpr>(getImm());
    if (!CE)
      return true;
    int64_t Value = CE->getValue();
    return isInt<4>(Value);
  }

  /// Check if immediate is in range for 12-bit signed (branches)
  bool isSimm12() const {
    if (!isImm())
      return false;
    const MCConstantExpr *CE = dyn_cast<MCConstantExpr>(getImm());
    if (!CE)
      return true;
    int64_t Value = CE->getValue();
    return isInt<12>(Value);
  }

  /// Check if immediate is in range for 16-bit
  bool isImm16() const {
    if (!isImm())
      return false;
    const MCConstantExpr *CE = dyn_cast<MCConstantExpr>(getImm());
    if (!CE)
      return true;
    int64_t Value = CE->getValue();
    return isUInt<16>(Value) || isInt<16>(Value);
  }

  /// Check for unsigned 4-bit immediate (for I/O ports)
  bool isUimm4() const {
    if (!isImm())
      return false;
    const MCConstantExpr *CE = dyn_cast<MCConstantExpr>(getImm());
    if (!CE)
      return false;
    int64_t Value = CE->getValue();
    return isUInt<4>(Value);
  }

  bool isUImm4() const { return isUimm4(); }

  /// Check for unsigned 8-bit immediate
  bool isUImm8() const {
    if (!isImm())
      return false;
    const MCConstantExpr *CE = dyn_cast<MCConstantExpr>(getImm());
    if (!CE)
      return true;
    int64_t Value = CE->getValue();
    return isUInt<8>(Value);
  }

  bool isPCRel8() const { return isImm(); }
  bool isPCRel12() const { return isImm(); }
  bool isAddr16() const { return isImm(); }
  bool isPort4() const { return isUimm4(); }
  bool isPort8() const { return isUImm8(); }

  void print(raw_ostream &OS, const MCAsmInfo &MAI) const override {
    switch (Kind) {
    case Token:
      OS << "Token: " << Tok.Data;
      break;
    case Register:
      OS << "Register: " << Reg.RegNum;
      break;
    case Immediate:
      OS << "Immediate: ";
      MAI.printExpr(OS, *Imm.Val);
      break;
    case Memory:
      OS << "Memory: Base=" << Mem.BaseReg << " Offset=";
      if (Mem.Offset)
        MAI.printExpr(OS, *Mem.Offset);
      else
        OS << "0";
      break;
    }
  }

  static std::unique_ptr<SampoOperand> createToken(StringRef Str, SMLoc S) {
    auto Op = std::make_unique<SampoOperand>(Token);
    Op->Tok.Data = Str;
    Op->StartLoc = S;
    Op->EndLoc = S;
    return Op;
  }

  static std::unique_ptr<SampoOperand> createReg(unsigned RegNo, SMLoc S,
                                                  SMLoc E) {
    auto Op = std::make_unique<SampoOperand>(Register);
    Op->Reg.RegNum = RegNo;
    Op->StartLoc = S;
    Op->EndLoc = E;
    return Op;
  }

  static std::unique_ptr<SampoOperand> createImm(const MCExpr *Val, SMLoc S,
                                                  SMLoc E) {
    auto Op = std::make_unique<SampoOperand>(Immediate);
    Op->Imm.Val = Val;
    Op->StartLoc = S;
    Op->EndLoc = E;
    return Op;
  }

  static std::unique_ptr<SampoOperand> createMem(unsigned Base,
                                                  const MCExpr *Offset,
                                                  SMLoc S, SMLoc E) {
    auto Op = std::make_unique<SampoOperand>(Memory);
    Op->Mem.BaseReg = Base;
    Op->Mem.Offset = Offset;
    Op->StartLoc = S;
    Op->EndLoc = E;
    return Op;
  }

  void addRegOperands(MCInst &Inst, unsigned N) const {
    assert(N == 1 && "Invalid number of operands!");
    Inst.addOperand(MCOperand::createReg(getReg()));
  }

  void addImmOperands(MCInst &Inst, unsigned N) const {
    assert(N == 1 && "Invalid number of operands!");
    if (const MCConstantExpr *CE = dyn_cast<MCConstantExpr>(getImm()))
      Inst.addOperand(MCOperand::createImm(CE->getValue()));
    else
      Inst.addOperand(MCOperand::createExpr(getImm()));
  }

  void addMemOperands(MCInst &Inst, unsigned N) const {
    assert(N == 2 && "Invalid number of operands!");
    Inst.addOperand(MCOperand::createReg(getMemBase()));
    if (getMemOffset())
      if (const MCConstantExpr *CE = dyn_cast<MCConstantExpr>(getMemOffset()))
        Inst.addOperand(MCOperand::createImm(CE->getValue()));
      else
        Inst.addOperand(MCOperand::createExpr(getMemOffset()));
    else
      Inst.addOperand(MCOperand::createImm(0));
  }

  // Type checking for TableGen
  bool isGPR() const { return isReg(); }
  bool isGPRnoSP() const { return isReg(); }
  bool isGPRAll() const { return isReg(); }

  void addSimm8Operands(MCInst &Inst, unsigned N) const { addImmOperands(Inst, N); }
  void addSimm12Operands(MCInst &Inst, unsigned N) const { addImmOperands(Inst, N); }
  void addImm16Operands(MCInst &Inst, unsigned N) const { addImmOperands(Inst, N); }
  void addUimm4Operands(MCInst &Inst, unsigned N) const { addImmOperands(Inst, N); }
  void addPCRel8Operands(MCInst &Inst, unsigned N) const { addImmOperands(Inst, N); }
  void addPCRel12Operands(MCInst &Inst, unsigned N) const { addImmOperands(Inst, N); }
  void addAddr16Operands(MCInst &Inst, unsigned N) const { addImmOperands(Inst, N); }
  void addPort4Operands(MCInst &Inst, unsigned N) const { addImmOperands(Inst, N); }
  void addPort8Operands(MCInst &Inst, unsigned N) const { addImmOperands(Inst, N); }
};

class SampoAsmParser : public MCTargetAsmParser {
  MCAsmParser &Parser;
  const MCRegisterInfo *MRI;

  SMLoc getLoc() const { return getParser().getTok().getLoc(); }

  bool parseRegister(MCRegister &Reg, SMLoc &StartLoc, SMLoc &EndLoc) override;
  ParseStatus tryParseRegister(MCRegister &Reg, SMLoc &StartLoc,
                               SMLoc &EndLoc) override;
  bool parseInstruction(ParseInstructionInfo &Info, StringRef Name,
                        SMLoc NameLoc, OperandVector &Operands) override;
  bool matchAndEmitInstruction(SMLoc IDLoc, unsigned &Opcode,
                               OperandVector &Operands, MCStreamer &Out,
                               uint64_t &ErrorInfo,
                               bool MatchingInlineAsm) override;

  bool parseOperand(OperandVector &Operands, StringRef Mnemonic);
  bool parseMemoryOperand(OperandVector &Operands);

  // Auto-generated match functions
  unsigned validateTargetOperandClass(MCParsedAsmOperand &Op,
                                      unsigned Kind) override;

#define GET_ASSEMBLER_HEADER
#include "SampoGenAsmMatcher.inc"

public:
  enum SampoMatchResultTy {
#define GET_OPERAND_DIAGNOSTIC_TYPES
#include "SampoGenAsmMatcher.inc"
#undef GET_OPERAND_DIAGNOSTIC_TYPES
  };

  SampoAsmParser(const MCSubtargetInfo &STI, MCAsmParser &Parser,
                  const MCInstrInfo &MII, const MCTargetOptions &Options)
      : MCTargetAsmParser(Options, STI, MII), Parser(Parser) {
    MCAsmParserExtension::Initialize(Parser);
    MRI = getContext().getRegisterInfo();

    // Initialize available features
    setAvailableFeatures(ComputeAvailableFeatures(getSTI().getFeatureBits()));
  }
};

} // end anonymous namespace

#define GET_REGISTER_MATCHER
#define GET_MATCHER_IMPLEMENTATION
#include "SampoGenAsmMatcher.inc"

bool SampoAsmParser::parseRegister(MCRegister &Reg, SMLoc &StartLoc,
                                    SMLoc &EndLoc) {
  return tryParseRegister(Reg, StartLoc, EndLoc).isFailure();
}

ParseStatus SampoAsmParser::tryParseRegister(MCRegister &Reg, SMLoc &StartLoc,
                                              SMLoc &EndLoc) {
  const AsmToken &Tok = getParser().getTok();
  StartLoc = Tok.getLoc();
  EndLoc = Tok.getEndLoc();

  if (Tok.isNot(AsmToken::Identifier))
    return ParseStatus::NoMatch;

  StringRef Name = Tok.getString().lower();

  // Try to match register name
  Reg = MatchRegisterName(Name);
  if (Reg == Sampo::NoRegister) {
    // Try alternate names (r0-r15 vs zero, ra, sp, etc.)
    Reg = MatchRegisterAltName(Name);
  }

  if (Reg == Sampo::NoRegister)
    return ParseStatus::NoMatch;

  getParser().Lex();  // Consume the register token
  return ParseStatus::Success;
}

bool SampoAsmParser::parseOperand(OperandVector &Operands, StringRef Mnemonic) {
  SMLoc StartLoc = getLoc();

  // Try to parse as register
  MCRegister Reg;
  SMLoc EndLoc;
  if (tryParseRegister(Reg, StartLoc, EndLoc).isSuccess()) {
    Operands.push_back(SampoOperand::createReg(Reg, StartLoc, EndLoc));
    return false;
  }

  // Try to parse memory operand: offset(base) or (base)
  if (parseMemoryOperand(Operands))
    return true;
  if (!Operands.empty() && Operands.back()->isMem())
    return false;

  // Try to parse as immediate or expression
  const MCExpr *Expr;
  if (getParser().parseExpression(Expr))
    return true;

  EndLoc = getLoc();
  Operands.push_back(SampoOperand::createImm(Expr, StartLoc, EndLoc));
  return false;
}

bool SampoAsmParser::parseMemoryOperand(OperandVector &Operands) {
  SMLoc StartLoc = getLoc();
  const MCExpr *Offset = nullptr;
  unsigned BaseReg = Sampo::NoRegister;

  // Check for parenthesized expression: offset(base) or (base)
  AsmToken::TokenKind Tok = getParser().getTok().getKind();

  // Parse optional offset before parenthesis
  if (Tok != AsmToken::LParen) {
    // Not a memory operand
    return false;
  }

  // Parse (base) form
  if (Tok == AsmToken::LParen) {
    getParser().Lex();  // Consume '('

    // Parse base register
    MCRegister Reg;
    SMLoc RegStart, RegEnd;
    if (tryParseRegister(Reg, RegStart, RegEnd).isFailure()) {
      return true;  // Error
    }
    BaseReg = Reg;

    // Expect closing paren
    if (getParser().getTok().isNot(AsmToken::RParen)) {
      Error(getLoc(), "expected ')'");
      return true;
    }
    getParser().Lex();  // Consume ')'

    SMLoc EndLoc = getLoc();
    Operands.push_back(SampoOperand::createMem(BaseReg, Offset, StartLoc, EndLoc));
    return false;
  }

  return false;
}

bool SampoAsmParser::parseInstruction(ParseInstructionInfo &Info,
                                       StringRef Name, SMLoc NameLoc,
                                       OperandVector &Operands) {
  // First operand is the mnemonic itself
  Operands.push_back(SampoOperand::createToken(Name, NameLoc));

  // If no operands, we're done
  if (getLexer().is(AsmToken::EndOfStatement))
    return false;

  // Parse operands
  while (true) {
    if (parseOperand(Operands, Name))
      return true;

    // Check for comma
    if (getLexer().is(AsmToken::Comma)) {
      getParser().Lex();  // Consume comma
      continue;
    }

    // Check for end of statement
    if (getLexer().is(AsmToken::EndOfStatement))
      break;

    return Error(getLoc(), "unexpected token in operand list");
  }

  return false;
}

bool SampoAsmParser::matchAndEmitInstruction(SMLoc IDLoc, unsigned &Opcode,
                                              OperandVector &Operands,
                                              MCStreamer &Out,
                                              uint64_t &ErrorInfo,
                                              bool MatchingInlineAsm) {
  MCInst Inst;
  unsigned MatchResult =
      MatchInstructionImpl(Operands, Inst, ErrorInfo, MatchingInlineAsm);

  switch (MatchResult) {
  case Match_Success:
    Inst.setLoc(IDLoc);
    Out.emitInstruction(Inst, getSTI());
    return false;

  case Match_MissingFeature:
    return Error(IDLoc, "instruction requires a CPU feature not available");

  case Match_InvalidOperand: {
    SMLoc ErrorLoc = IDLoc;
    if (ErrorInfo != ~0ULL) {
      if (ErrorInfo >= Operands.size())
        return Error(IDLoc, "too few operands for instruction");

      ErrorLoc = ((SampoOperand &)*Operands[ErrorInfo]).getStartLoc();
      if (ErrorLoc == SMLoc())
        ErrorLoc = IDLoc;
    }
    return Error(ErrorLoc, "invalid operand for instruction");
  }

  case Match_MnemonicFail:
    return Error(IDLoc, "unrecognized instruction mnemonic");

  default:
    return true;
  }
}

unsigned SampoAsmParser::validateTargetOperandClass(MCParsedAsmOperand &AsmOp,
                                                     unsigned Kind) {
  SampoOperand &Op = static_cast<SampoOperand &>(AsmOp);

  // Check register class constraints
  if (Op.isReg()) {
    // All GPR constraints are the same for now
    return Match_Success;
  }

  return Match_InvalidOperand;
}

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeSampoAsmParser() {
  RegisterMCAsmParser<SampoAsmParser> X(getTheSampoTarget());
}
