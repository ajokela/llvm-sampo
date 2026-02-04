//===-- SampoInstrFormats.td - Sampo Instruction Formats ----*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Sampo Instruction Format Definitions.
//
// Sampo uses fixed-width instruction formats:
// - 16-bit base instructions (Formats R, I, S, B, J)
// - 32-bit extended instructions (Format X)
//
// Format R: [15:12]=op  [11:8]=Rd   [7:4]=Rs1  [3:0]=Rs2/func
// Format I: [15:12]=op  [11:8]=Rd   [7:0]=imm8
// Format S: [15:12]=op  [11:8]=imm4 [7:4]=Rs1  [3:0]=Rs2
// Format B: [15:12]=op  [11:8]=cond [7:0]=offset8
// Format J: [15:12]=op  [11:0]=offset12
// Format X: [31:28]=0xF [27:24]=Rd  [23:20]=Rs [19:16]=sub [15:0]=imm16
//
//===----------------------------------------------------------------------===//

//===----------------------------------------------------------------------===//
//  Operand definitions
//===----------------------------------------------------------------------===//

class SampoAsmOperand<string name> : AsmOperandClass {
  let Name = name;
  let DiagnosticType = !strconcat("Invalid", name);
}

class ImmediateAsmOperand<string name> : SampoAsmOperand<name> {
  let RenderMethod = "addImmOperands";
  let DiagnosticType = "immediate";
}

/// 4-bit unsigned immediate (0-15)
def uimm4 : Operand<i32> {
  let ParserMatchClass = ImmediateAsmOperand<"UImm4">;
  let DecoderMethod = "decodeUImmOperand<4>";
  let OperandType = "OPERAND_UIMM4";
  let OperandNamespace = "SampoOp";
  let Type = i8;
}

/// 4-bit signed immediate (-8 to +7)
def simm4 : Operand<i32> {
  let ParserMatchClass = ImmediateAsmOperand<"SImm4">;
  let DecoderMethod = "decodeSImmOperand<4>";
  let OperandType = "OPERAND_SIMM4";
  let OperandNamespace = "SampoOp";
  let Type = i8;
}

/// 8-bit unsigned immediate (0-255)
def uimm8 : Operand<i32> {
  let ParserMatchClass = ImmediateAsmOperand<"UImm8">;
  let DecoderMethod = "decodeUImmOperand<8>";
  let OperandType = "OPERAND_UIMM8";
  let OperandNamespace = "SampoOp";
  let Type = i8;
}

/// 8-bit signed immediate (-128 to +127)
def simm8 : Operand<i32> {
  let ParserMatchClass = ImmediateAsmOperand<"SImm8">;
  let DecoderMethod = "decodeSImmOperand<8>";
  let OperandType = "OPERAND_SIMM8";
  let OperandNamespace = "SampoOp";
  let Type = i8;
}

/// 12-bit signed offset for jumps (word-aligned, so effective range is larger)
def pcrel12 : Operand<i32> {
  let ParserMatchClass = SampoAsmOperand<"PCRel12">;
  let DecoderMethod = "decodeSImmOperand<12>";
  let PrintMethod = "printBranchOperand";
  let OperandType = "OPERAND_PCREL12";
  let OperandNamespace = "SampoOp";
}

/// 8-bit signed offset for branches (word-aligned)
def pcrel8 : Operand<i32> {
  let ParserMatchClass = SampoAsmOperand<"PCRel8">;
  let DecoderMethod = "decodeSImmOperand<8>";
  let PrintMethod = "printBranchOperand";
  let OperandType = "OPERAND_PCREL8";
  let OperandNamespace = "SampoOp";
}

/// 16-bit immediate
def imm16 : Operand<i32> {
  let ParserMatchClass = ImmediateAsmOperand<"Imm16">;
  let DecoderMethod = "decodeUImmOperand<16>";
  let OperandType = "OPERAND_IMM16";
  let OperandNamespace = "SampoOp";
  let Type = i16;
}

/// 16-bit address
def addr16 : Operand<i32> {
  let ParserMatchClass = SampoAsmOperand<"Addr16">;
  let DecoderMethod = "decodeUImmOperand<16>";
  let OperandType = "OPERAND_ADDR16";
  let OperandNamespace = "SampoOp";
  let Type = i16;
}

/// Port number for IN/OUT (4-bit in base instructions)
def port4 : Operand<i32> {
  let ParserMatchClass = ImmediateAsmOperand<"Port4">;
  let DecoderMethod = "decodeUImmOperand<4>";
  let OperandType = "OPERAND_PORT4";
  let OperandNamespace = "SampoOp";
  let Type = i8;
}

/// Port number for INX/OUTX (8-bit in extended instructions)
def port8 : Operand<i32> {
  let ParserMatchClass = ImmediateAsmOperand<"Port8">;
  let DecoderMethod = "decodeUImmOperand<8>";
  let OperandType = "OPERAND_PORT8";
  let OperandNamespace = "SampoOp";
  let Type = i8;
}

/// Memory operand for labels
def brtarget : Operand<OtherVT>;

//===----------------------------------------------------------------------===//
//  Base instruction class
//===----------------------------------------------------------------------===//

class SampoInst<dag outs, dag ins, string asmstr, list<dag> pattern = []>
    : Instruction {
  let Namespace = "Sampo";

  dag OutOperandList = outs;
  dag InOperandList = ins;
  let AsmString = asmstr;
  let Pattern = pattern;

  // Conservative defaults for MC layer
  let mayLoad = false;
  let mayStore = false;
  let hasSideEffects = false;

  let DecoderNamespace = "Sampo";
}

//===----------------------------------------------------------------------===//
//  Format R: Register-Register Operations (16-bit)
//
//  15       12 11      8 7       4 3       0
//  +----------+---------+---------+---------+
//  |  opcode  |   Rd    |   Rs1   |   Rs2   |
//  +----------+---------+---------+---------+
//===----------------------------------------------------------------------===//

class FormatR<bits<4> opcode, dag outs, dag ins, string asmstr,
              list<dag> pattern = []>
    : SampoInst<outs, ins, asmstr, pattern> {
  bits<4> rd;
  bits<4> rs1;
  bits<4> rs2;

  bits<16> Inst;
  let Inst{15-12} = opcode;
  let Inst{11-8}  = rd;
  let Inst{7-4}   = rs1;
  let Inst{3-0}   = rs2;

  let Size = 2;
}

// Format R with func field instead of rs2 (for unary ops and shifts)
class FormatRFunc<bits<4> opcode, bits<4> func, dag outs, dag ins,
                  string asmstr, list<dag> pattern = []>
    : SampoInst<outs, ins, asmstr, pattern> {
  bits<4> rd;
  bits<4> rs1;

  bits<16> Inst;
  let Inst{15-12} = opcode;
  let Inst{11-8}  = rd;
  let Inst{7-4}   = rs1;
  let Inst{3-0}   = func;

  let Size = 2;
}

//===----------------------------------------------------------------------===//
//  Format I: Immediate Operations (16-bit)
//
//  15       12 11      8 7                 0
//  +----------+---------+-------------------+
//  |  opcode  |   Rd    |       imm8        |
//  +----------+---------+-------------------+
//===----------------------------------------------------------------------===//

class FormatI<bits<4> opcode, dag outs, dag ins, string asmstr,
              list<dag> pattern = []>
    : SampoInst<outs, ins, asmstr, pattern> {
  bits<4> rd;
  bits<8> imm;

  bits<16> Inst;
  let Inst{15-12} = opcode;
  let Inst{11-8}  = rd;
  let Inst{7-0}   = imm;

  let Size = 2;
}

//===----------------------------------------------------------------------===//
//  Format S: Store Operations (16-bit)
//
//  15       12 11      8 7       4 3       0
//  +----------+---------+---------+---------+
//  |  opcode  |  imm4   |   Rs1   |   Rs2   |
//  +----------+---------+---------+---------+
//
//  Address = Rs1 + sign_extend(imm4), data from Rs2
//===----------------------------------------------------------------------===//

class FormatS<bits<4> opcode, dag outs, dag ins, string asmstr,
              list<dag> pattern = []>
    : SampoInst<outs, ins, asmstr, pattern> {
  bits<4> imm;
  bits<4> rs1;
  bits<4> rs2;

  bits<16> Inst;
  let Inst{15-12} = opcode;
  let Inst{11-8}  = imm;
  let Inst{7-4}   = rs1;
  let Inst{3-0}   = rs2;

  let Size = 2;
}

//===----------------------------------------------------------------------===//
//  Format B: Branch Operations (16-bit)
//
//  15       12 11      8 7                 0
//  +----------+---------+-------------------+
//  |  opcode  |  cond   |     offset8       |
//  +----------+---------+-------------------+
//
//  Target: PC = PC + 2 + sign_extend(offset8) * 2
//===----------------------------------------------------------------------===//

class FormatB<bits<4> opcode, bits<4> cond, dag outs, dag ins,
              string asmstr, list<dag> pattern = []>
    : SampoInst<outs, ins, asmstr, pattern> {
  bits<8> offset;

  bits<16> Inst;
  let Inst{15-12} = opcode;
  let Inst{11-8}  = cond;
  let Inst{7-0}   = offset;

  let Size = 2;
  let isBranch = true;
  let isTerminator = true;
}

//===----------------------------------------------------------------------===//
//  Format J: Jump Operations (16-bit)
//
//  15       12 11                          0
//  +----------+-----------------------------+
//  |  opcode  |         offset12            |
//  +----------+-----------------------------+
//
//  Target: PC = PC + 2 + sign_extend(offset12) * 2
//===----------------------------------------------------------------------===//

class FormatJ<bits<4> opcode, dag outs, dag ins, string asmstr,
              list<dag> pattern = []>
    : SampoInst<outs, ins, asmstr, pattern> {
  bits<12> offset;

  bits<16> Inst;
  let Inst{15-12} = opcode;
  let Inst{11-0}  = offset;

  let Size = 2;
}

//===----------------------------------------------------------------------===//
//  Format X: Extended Operations (32-bit)
//
//  Word 0:
//  15       12 11      8 7       4 3       0
//  +----------+---------+---------+---------+
//  |   0xF    |   Rd    |   Rs    |   sub   |
//  +----------+---------+---------+---------+
//
//  Word 1:
//  15                                      0
//  +---------------------------------------+
//  |               imm16                   |
//  +---------------------------------------+
//===----------------------------------------------------------------------===//

class FormatX<bits<4> subop, dag outs, dag ins, string asmstr,
              list<dag> pattern = []>
    : SampoInst<outs, ins, asmstr, pattern> {
  bits<4> rd;
  bits<4> rs;
  bits<16> imm;

  bits<32> Inst;
  let Inst{31-28} = 0xF;     // Extended opcode prefix
  let Inst{27-24} = rd;
  let Inst{23-20} = rs;
  let Inst{19-16} = subop;
  let Inst{15-0}  = imm;

  let Size = 4;
}

// Extended format without source register (for LIX, JX, JALX)
class FormatXNoRs<bits<4> subop, dag outs, dag ins, string asmstr,
                  list<dag> pattern = []>
    : SampoInst<outs, ins, asmstr, pattern> {
  bits<4> rd;
  bits<16> imm;

  bits<32> Inst;
  let Inst{31-28} = 0xF;
  let Inst{27-24} = rd;
  let Inst{23-20} = 0;       // Rs unused
  let Inst{19-16} = subop;
  let Inst{15-0}  = imm;

  let Size = 4;
}

//===----------------------------------------------------------------------===//
//  Condition codes for branch instructions
//===----------------------------------------------------------------------===//

class SampoCondCode<bits<4> val, string name, string flagExpr> {
  bits<4> cc = val;
  string Name = name;
  string FlagExpr = flagExpr;
}

def CC_EQ  : SampoCondCode<0x0, "eq",  "Z=1">;         // Equal
def CC_NE  : SampoCondCode<0x1, "ne",  "Z=0">;         // Not equal
def CC_LT  : SampoCondCode<0x2, "lt",  "N!=V">;        // Less than (signed)
def CC_GE  : SampoCondCode<0x3, "ge",  "N=V">;         // Greater or equal (signed)
def CC_LTU : SampoCondCode<0x4, "ltu", "C=0">;         // Less than (unsigned)
def CC_GEU : SampoCondCode<0x5, "geu", "C=1">;         // Greater or equal (unsigned)
def CC_MI  : SampoCondCode<0x6, "mi",  "N=1">;         // Minus (negative)
def CC_PL  : SampoCondCode<0x7, "pl",  "N=0">;         // Plus (positive/zero)
def CC_VS  : SampoCondCode<0x8, "vs",  "V=1">;         // Overflow set
def CC_VC  : SampoCondCode<0x9, "vc",  "V=0">;         // Overflow clear
def CC_CS  : SampoCondCode<0xA, "cs",  "C=1">;         // Carry set
def CC_CC  : SampoCondCode<0xB, "cc",  "C=0">;         // Carry clear
def CC_GT  : SampoCondCode<0xC, "gt",  "Z=0,N=V">;     // Greater than (signed)
def CC_LE  : SampoCondCode<0xD, "le",  "Z=1|N!=V">;    // Less or equal (signed)
def CC_HI  : SampoCondCode<0xE, "hi",  "C=1,Z=0">;     // Higher (unsigned)
def CC_LS  : SampoCondCode<0xF, "ls",  "C=0|Z=1">;     // Lower or same (unsigned)

//===----------------------------------------------------------------------===//
//  Pseudo instructions
//===----------------------------------------------------------------------===//

class SampoPseudo<dag outs, dag ins, string asmstr, list<dag> pattern = []>
    : SampoInst<outs, ins, asmstr, pattern> {
  let isPseudo = 1;
  let isCodeGenOnly = 1;
}
