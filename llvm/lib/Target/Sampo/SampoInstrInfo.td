//===-- SampoInstrInfo.td - Target Description for Sampo ---*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file describes the Sampo instructions in TableGen format.
//
// Opcode Map:
// 0x0: ADD      0x8: BRANCH
// 0x1: SUB      0x9: JUMP
// 0x2: AND      0xA: SHIFT
// 0x3: OR       0xB: MULDIV
// 0x4: XOR      0xC: MISC (stack, block ops)
// 0x5: ADDI     0xD: I/O
// 0x6: LOAD     0xE: SYSTEM
// 0x7: STORE    0xF: EXTENDED (32-bit)
//
//===----------------------------------------------------------------------===//

include "SampoInstrFormats.td"

//===----------------------------------------------------------------------===//
//  Arithmetic Instructions (Opcode 0x0 - ADD, 0x1 - SUB)
//===----------------------------------------------------------------------===//

let Defs = [FLAGS] in {

// ADD Rd, Rs1, Rs2  - Rd = Rs1 + Rs2
def ADD : FormatR<0x0, (outs GPR:$rd), (ins GPRAll:$rs1, GPRAll:$rs2),
                  "ADD\t$rd, $rs1, $rs2",
                  [(set GPR:$rd, (add GPRAll:$rs1, GPRAll:$rs2))]>;

// SUB Rd, Rs1, Rs2  - Rd = Rs1 - Rs2
def SUB : FormatR<0x1, (outs GPR:$rd), (ins GPRAll:$rs1, GPRAll:$rs2),
                  "SUB\t$rd, $rs1, $rs2",
                  [(set GPR:$rd, (sub GPRAll:$rs1, GPRAll:$rs2))]>;

// ADC - Add with Carry: rd = rd + rs1 + carry (func = 0x2)
def ADC : FormatRFunc<0x0, 0x2, (outs GPR:$rd), (ins GPR:$rd_in, GPRAll:$rs1),
                      "ADC\t$rd, $rs1", []> {
  let Constraints = "$rd = $rd_in";
}

// SBC - Subtract with Carry: rd = rd - rs1 - carry (func = 0x3)
def SBC : FormatRFunc<0x0, 0x3, (outs GPR:$rd), (ins GPR:$rd_in, GPRAll:$rs1),
                      "SBC\t$rd, $rs1", []> {
  let Constraints = "$rd = $rd_in";
}

// NEG - Negate (func = 0x8)
def NEG : FormatRFunc<0x0, 0x8, (outs GPR:$rd), (ins GPRAll:$rs1),
                      "NEG\t$rd, $rs1",
                      [(set GPR:$rd, (sub 0, GPRAll:$rs1))]>;

// ADDI Rd, imm8  - Rd = Rd + sign_extend(imm8)
def ADDI : FormatI<0x5, (outs GPR:$rd), (ins GPR:$rd_in, simm8:$imm),
                   "ADDI\t$rd, $imm", []> {
  let Constraints = "$rd = $rd_in";
}

} // Defs = [FLAGS]

//===----------------------------------------------------------------------===//
//  Logic Instructions (Opcode 0x2 - AND, 0x3 - OR, 0x4 - XOR)
//===----------------------------------------------------------------------===//

let Defs = [FLAGS] in {

// AND Rd, Rs1, Rs2  - Rd = Rs1 & Rs2
def AND : FormatR<0x2, (outs GPR:$rd), (ins GPRAll:$rs1, GPRAll:$rs2),
                  "AND\t$rd, $rs1, $rs2",
                  [(set GPR:$rd, (and GPRAll:$rs1, GPRAll:$rs2))]>;

// OR Rd, Rs1, Rs2  - Rd = Rs1 | Rs2
def OR : FormatR<0x3, (outs GPR:$rd), (ins GPRAll:$rs1, GPRAll:$rs2),
                 "OR\t$rd, $rs1, $rs2",
                 [(set GPR:$rd, (or GPRAll:$rs1, GPRAll:$rs2))]>;

// XOR Rd, Rs1, Rs2  - Rd = Rs1 ^ Rs2
def XOR : FormatR<0x4, (outs GPR:$rd), (ins GPRAll:$rs1, GPRAll:$rs2),
                  "XOR\t$rd, $rs1, $rs2",
                  [(set GPR:$rd, (xor GPRAll:$rs1, GPRAll:$rs2))]>;

// NOT Rd, Rs1  - Rd = ~Rs1 (func = 0x7 in R format)
def NOT : FormatRFunc<0x0, 0x7, (outs GPR:$rd), (ins GPRAll:$rs1),
                      "NOT\t$rd, $rs1",
                      [(set GPR:$rd, (not GPRAll:$rs1))]>;

} // Defs = [FLAGS]

//===----------------------------------------------------------------------===//
//  Load Instructions (Opcode 0x6)
//===----------------------------------------------------------------------===//

let mayLoad = true, isCodeGenOnly = 1 in {

// LW Rd, Rs1  - Load word from address in Rs1
def LW : FormatRFunc<0x6, 0x0, (outs GPR:$rd), (ins GPRAll:$rs1),
                     "LW\t$rd, ($rs1)",
                     [(set GPR:$rd, (load GPRAll:$rs1))]>;

// LB Rd, Rs1  - Load byte, sign extend
def LB : FormatRFunc<0x6, 0x1, (outs GPR:$rd), (ins GPRAll:$rs1),
                     "LB\t$rd, ($rs1)",
                     [(set GPR:$rd, (sextloadi8 GPRAll:$rs1))]>;

// LBU Rd, Rs1  - Load byte, zero extend
def LBU : FormatRFunc<0x6, 0x2, (outs GPR:$rd), (ins GPRAll:$rs1),
                      "LBU\t$rd, ($rs1)",
                      [(set GPR:$rd, (zextloadi8 GPRAll:$rs1))]>;

// LW with fixed offsets (offset encoded in func field)
def LW_2 : FormatRFunc<0x6, 0x3, (outs GPR:$rd), (ins GPRAll:$rs1),
                       "LW\t$rd, 2($rs1)", []>;
def LW_4 : FormatRFunc<0x6, 0x4, (outs GPR:$rd), (ins GPRAll:$rs1),
                       "LW\t$rd, 4($rs1)", []>;
def LW_6 : FormatRFunc<0x6, 0x5, (outs GPR:$rd), (ins GPRAll:$rs1),
                       "LW\t$rd, 6($rs1)", []>;
def LW_M2 : FormatRFunc<0x6, 0x6, (outs GPR:$rd), (ins GPRAll:$rs1),
                        "LW\t$rd, -2($rs1)", []>;
def LW_M4 : FormatRFunc<0x6, 0x7, (outs GPR:$rd), (ins GPRAll:$rs1),
                        "LW\t$rd, -4($rs1)", []>;

} // mayLoad = true, isCodeGenOnly = 1

let mayLoad = true in {

// LUI Rd, Rs1  - Load upper immediate (shift left 8)
def LUI : FormatRFunc<0x6, 0x8, (outs GPR:$rd), (ins GPRAll:$rs1),
                      "LUI\t$rd, $rs1", []>;

} // mayLoad = true

//===----------------------------------------------------------------------===//
//  Store Instructions (Opcode 0x7)
//===----------------------------------------------------------------------===//

let mayStore = true, isCodeGenOnly = 1 in {

// SW Rd, Rs1  - Store word (Rd is addr, Rs1 is value)
def SW : FormatRFunc<0x7, 0x0, (outs), (ins GPRAll:$rd, GPRAll:$rs1),
                     "SW\t$rs1, ($rd)",
                     [(store GPRAll:$rs1, GPRAll:$rd)]>;

// SB Rd, Rs1  - Store byte (Rd is addr, Rs1 is value)
def SB : FormatRFunc<0x7, 0x1, (outs), (ins GPRAll:$rd, GPRAll:$rs1),
                     "SB\t$rs1, ($rd)",
                     [(truncstorei8 GPRAll:$rs1, GPRAll:$rd)]>;

// SW with fixed offsets (rd=addr, rs1=value)
def SW_2 : FormatRFunc<0x7, 0x2, (outs), (ins GPRAll:$rd, GPRAll:$rs1),
                       "SW\t$rs1, 2($rd)", []>;
def SW_4 : FormatRFunc<0x7, 0x3, (outs), (ins GPRAll:$rd, GPRAll:$rs1),
                       "SW\t$rs1, 4($rd)", []>;
def SW_6 : FormatRFunc<0x7, 0x4, (outs), (ins GPRAll:$rd, GPRAll:$rs1),
                       "SW\t$rs1, 6($rd)", []>;
def SW_M2 : FormatRFunc<0x7, 0x5, (outs), (ins GPRAll:$rd, GPRAll:$rs1),
                        "SW\t$rs1, -2($rd)", []>;
def SW_M4 : FormatRFunc<0x7, 0x6, (outs), (ins GPRAll:$rd, GPRAll:$rs1),
                        "SW\t$rs1, -4($rd)", []>;

} // mayStore = true, isCodeGenOnly = 1

//===----------------------------------------------------------------------===//
//  Branch Instructions (Opcode 0x8)
//===----------------------------------------------------------------------===//

let Uses = [FLAGS] in {

def BEQ  : FormatB<0x8, 0x0, (outs), (ins pcrel8:$offset), "BEQ\t$offset", []>;
def BNE  : FormatB<0x8, 0x1, (outs), (ins pcrel8:$offset), "BNE\t$offset", []>;
def BLT  : FormatB<0x8, 0x2, (outs), (ins pcrel8:$offset), "BLT\t$offset", []>;
def BGE  : FormatB<0x8, 0x3, (outs), (ins pcrel8:$offset), "BGE\t$offset", []>;
def BLTU : FormatB<0x8, 0x4, (outs), (ins pcrel8:$offset), "BLTU\t$offset", []>;
def BGEU : FormatB<0x8, 0x5, (outs), (ins pcrel8:$offset), "BGEU\t$offset", []>;
def BMI  : FormatB<0x8, 0x6, (outs), (ins pcrel8:$offset), "BMI\t$offset", []>;
def BPL  : FormatB<0x8, 0x7, (outs), (ins pcrel8:$offset), "BPL\t$offset", []>;
def BVS  : FormatB<0x8, 0x8, (outs), (ins pcrel8:$offset), "BVS\t$offset", []>;
def BVC  : FormatB<0x8, 0x9, (outs), (ins pcrel8:$offset), "BVC\t$offset", []>;
def BCS  : FormatB<0x8, 0xA, (outs), (ins pcrel8:$offset), "BCS\t$offset", []>;
def BCC  : FormatB<0x8, 0xB, (outs), (ins pcrel8:$offset), "BCC\t$offset", []>;
def BGT  : FormatB<0x8, 0xC, (outs), (ins pcrel8:$offset), "BGT\t$offset", []>;
def BLE  : FormatB<0x8, 0xD, (outs), (ins pcrel8:$offset), "BLE\t$offset", []>;
def BHI  : FormatB<0x8, 0xE, (outs), (ins pcrel8:$offset), "BHI\t$offset", []>;
def BLS  : FormatB<0x8, 0xF, (outs), (ins pcrel8:$offset), "BLS\t$offset", []>;

} // Uses = [FLAGS]

//===----------------------------------------------------------------------===//
//  Jump Instructions (Opcode 0x9)
//===----------------------------------------------------------------------===//

// J offset12  - PC-relative jump
let isBranch = true, isTerminator = true, isBarrier = true in
def J : FormatJ<0x9, (outs), (ins pcrel12:$offset),
                "J\t$offset", []>;

// JR Rs1  - Jump register
let isBranch = true, isTerminator = true, isBarrier = true, isIndirectBranch = true in
def JR : FormatRFunc<0x9, 0x0, (outs), (ins GPRAll:$rs1),
                     "JR\t$rs1", []> {
  let rd = 0xF;  // Fixed Rd field
}

// JALR Rd, Rs1  - Jump and link register
// Caller-saved registers (R4-R11) are implicitly defined (clobbered) by calls
let isCall = true, Defs = [R4, R5, R6, R7, R8, R9, R10, R11] in
def JALR : FormatRFunc<0x9, 0x1, (outs GPR:$rd), (ins GPRAll:$rs1),
                       "JALR\t$rd, $rs1", []>;

//===----------------------------------------------------------------------===//
//  Shift Instructions (Opcode 0xA)
//===----------------------------------------------------------------------===//

let Defs = [FLAGS] in {

// Shift by 1
def SLL1 : FormatRFunc<0xA, 0x0, (outs GPR:$rd), (ins GPRAll:$rs1),
                       "SLL1\t$rd, $rs1", []>;
def SRL1 : FormatRFunc<0xA, 0x1, (outs GPR:$rd), (ins GPRAll:$rs1),
                       "SRL1\t$rd, $rs1", []>;
def SRA1 : FormatRFunc<0xA, 0x2, (outs GPR:$rd), (ins GPRAll:$rs1),
                       "SRA1\t$rd, $rs1", []>;
def ROL1 : FormatRFunc<0xA, 0x3, (outs GPR:$rd), (ins GPRAll:$rs1),
                       "ROL1\t$rd, $rs1", []>;
def ROR1 : FormatRFunc<0xA, 0x4, (outs GPR:$rd), (ins GPRAll:$rs1),
                       "ROR1\t$rd, $rs1", []>;
def RCL1 : FormatRFunc<0xA, 0x5, (outs GPR:$rd), (ins GPRAll:$rs1),
                       "RCL1\t$rd, $rs1", []>;
def RCR1 : FormatRFunc<0xA, 0x6, (outs GPR:$rd), (ins GPRAll:$rs1),
                       "RCR1\t$rd, $rs1", []>;

// SWAP - Swap high and low bytes
def SWAP : FormatRFunc<0xA, 0x7, (outs GPR:$rd), (ins GPRAll:$rs1),
                       "SWAP\t$rd, $rs1",
                       [(set GPR:$rd, (bswap GPRAll:$rs1))]>;

// Shift by 4
def SLL4 : FormatRFunc<0xA, 0x8, (outs GPR:$rd), (ins GPRAll:$rs1),
                       "SLL4\t$rd, $rs1", []>;
def SRL4 : FormatRFunc<0xA, 0x9, (outs GPR:$rd), (ins GPRAll:$rs1),
                       "SRL4\t$rd, $rs1", []>;
def SRA4 : FormatRFunc<0xA, 0xA, (outs GPR:$rd), (ins GPRAll:$rs1),
                       "SRA4\t$rd, $rs1", []>;
def ROL4 : FormatRFunc<0xA, 0xB, (outs GPR:$rd), (ins GPRAll:$rs1),
                       "ROL4\t$rd, $rs1", []>;

// Shift by 8
def SLL8 : FormatRFunc<0xA, 0xC, (outs GPR:$rd), (ins GPRAll:$rs1),
                       "SLL8\t$rd, $rs1", []>;
def SRL8 : FormatRFunc<0xA, 0xD, (outs GPR:$rd), (ins GPRAll:$rs1),
                       "SRL8\t$rd, $rs1", []>;
def SRA8 : FormatRFunc<0xA, 0xE, (outs GPR:$rd), (ins GPRAll:$rs1),
                       "SRA8\t$rd, $rs1", []>;
def ROL8 : FormatRFunc<0xA, 0xF, (outs GPR:$rd), (ins GPRAll:$rs1),
                       "ROL8\t$rd, $rs1", []>;

} // Defs = [FLAGS]

//===----------------------------------------------------------------------===//
//  Multiply/Divide Instructions (Opcode 0xB)
//===----------------------------------------------------------------------===//

let Defs = [FLAGS] in {

// MUL Rd, Rs1  - Rd = (Rd * Rs1)[15:0]
def MUL : FormatRFunc<0xB, 0x0, (outs GPR:$rd), (ins GPR:$rd_in, GPRAll:$rs1),
                      "MUL\t$rd, $rs1",
                      [(set GPR:$rd, (mul GPR:$rd_in, GPRAll:$rs1))]> {
  let Constraints = "$rd = $rd_in";
}

// MULH - High word of signed multiply
def MULH : FormatRFunc<0xB, 0x1, (outs GPR:$rd), (ins GPR:$rd_in, GPRAll:$rs1),
                       "MULH\t$rd, $rs1", []> {
  let Constraints = "$rd = $rd_in";
}

// MULHU - High word of unsigned multiply
def MULHU : FormatRFunc<0xB, 0x2, (outs GPR:$rd), (ins GPR:$rd_in, GPRAll:$rs1),
                        "MULHU\t$rd, $rs1", []> {
  let Constraints = "$rd = $rd_in";
}

// DIV - Signed divide
def DIV : FormatRFunc<0xB, 0x3, (outs GPR:$rd), (ins GPR:$rd_in, GPRAll:$rs1),
                      "DIV\t$rd, $rs1",
                      [(set GPR:$rd, (sdiv GPR:$rd_in, GPRAll:$rs1))]> {
  let Constraints = "$rd = $rd_in";
}

// DIVU - Unsigned divide
def DIVU : FormatRFunc<0xB, 0x4, (outs GPR:$rd), (ins GPR:$rd_in, GPRAll:$rs1),
                       "DIVU\t$rd, $rs1",
                       [(set GPR:$rd, (udiv GPR:$rd_in, GPRAll:$rs1))]> {
  let Constraints = "$rd = $rd_in";
}

// REM - Signed remainder
def REM : FormatRFunc<0xB, 0x5, (outs GPR:$rd), (ins GPR:$rd_in, GPRAll:$rs1),
                      "REM\t$rd, $rs1",
                      [(set GPR:$rd, (srem GPR:$rd_in, GPRAll:$rs1))]> {
  let Constraints = "$rd = $rd_in";
}

// REMU - Unsigned remainder
def REMU : FormatRFunc<0xB, 0x6, (outs GPR:$rd), (ins GPR:$rd_in, GPRAll:$rs1),
                       "REMU\t$rd, $rs1",
                       [(set GPR:$rd, (urem GPR:$rd_in, GPRAll:$rs1))]> {
  let Constraints = "$rd = $rd_in";
}

// DAA - Decimal adjust for BCD
def DAA : FormatRFunc<0xB, 0x7, (outs GPR:$rd), (ins GPR:$rd_in),
                      "DAA\t$rd", []> {
  let Constraints = "$rd = $rd_in";
  let rs1 = 0;
}

} // Defs = [FLAGS]

//===----------------------------------------------------------------------===//
//  Miscellaneous Instructions (Opcode 0xC)
//===----------------------------------------------------------------------===//

// PUSH Rs1  - SP = SP - 2; mem[SP] = Rs1
let mayStore = true in
def PUSH : FormatRFunc<0xC, 0x0, (outs), (ins GPRAll:$rs1),
                       "PUSH\t$rs1", []> {
  let rd = 0;
  let Uses = [R2];
  let Defs = [R2];
}

// POP Rd  - Rd = mem[SP]; SP = SP + 2
let mayLoad = true in
def POP : FormatRFunc<0xC, 0x1, (outs GPR:$rd), (ins),
                      "POP\t$rd", []> {
  let rs1 = 0;
  let Uses = [R2];
  let Defs = [R2];
}

// CMP Rd, Rs1  - Compare (set flags only)
let Defs = [FLAGS] in
def CMP : FormatRFunc<0xC, 0x2, (outs), (ins GPRAll:$rd, GPRAll:$rs1),
                      "CMP\t$rd, $rs1", []>;

// TEST Rd, Rs1  - AND and set flags only
let Defs = [FLAGS] in
def TEST : FormatRFunc<0xC, 0x3, (outs), (ins GPRAll:$rd, GPRAll:$rs1),
                       "TEST\t$rd, $rs1", []>;

// MOV Rd, Rs  - Move register (equivalent to ADD Rd, Rs, R0)
def MOV : FormatRFunc<0xC, 0x4, (outs GPR:$rd), (ins GPRAll:$rs1),
                      "MOV\t$rd, $rs1", []>;

// Block operations (use fixed register convention: R4=count, R5=src, R6=dst)
let Uses = [R4, R5, R6], Defs = [R4, R5, R6, FLAGS] in {
  def LDI : FormatRFunc<0xC, 0x5, (outs), (ins), "LDI", []> {
    let rd = 0; let rs1 = 0;
    let mayLoad = true; let mayStore = true;
  }
  def LDD : FormatRFunc<0xC, 0x6, (outs), (ins), "LDD", []> {
    let rd = 0; let rs1 = 0;
    let mayLoad = true; let mayStore = true;
  }
  def LDIR : FormatRFunc<0xC, 0x7, (outs), (ins), "LDIR", []> {
    let rd = 0; let rs1 = 0;
    let mayLoad = true; let mayStore = true;
  }
  def LDDR : FormatRFunc<0xC, 0x8, (outs), (ins), "LDDR", []> {
    let rd = 0; let rs1 = 0;
    let mayLoad = true; let mayStore = true;
  }
  def CPIR : FormatRFunc<0xC, 0x9, (outs), (ins), "CPIR", []> {
    let rd = 0; let rs1 = 0;
    let mayLoad = true;
  }
  def FILL : FormatRFunc<0xC, 0xA, (outs), (ins), "FILL", []> {
    let rd = 0; let rs1 = 0;
    let mayStore = true;
  }
}

// EXX - Exchange alternate registers R4-R11
let hasSideEffects = true in
def EXX : FormatRFunc<0xC, 0xB, (outs), (ins), "EXX", []> {
  let rd = 0; let rs1 = 0;
}

// GETF Rd - Get flags register
def GETF : FormatRFunc<0xC, 0xC, (outs GPR:$rd), (ins),
                       "GETF\t$rd", []> {
  let rs1 = 0;
  let Uses = [FLAGS];
}

// SETF Rs - Set flags register
def SETF : FormatRFunc<0xC, 0xD, (outs), (ins GPRAll:$rs1),
                       "SETF\t$rs1", []> {
  let rd = 0;
  let Defs = [FLAGS];
}

//===----------------------------------------------------------------------===//
//  I/O Instructions (Opcode 0xD)
//===----------------------------------------------------------------------===//

let hasSideEffects = true in {

// INI Rd, port  - Input from 4-bit port (opcode 0xD, func=0 implied by format)
def INI : FormatI<0xD, (outs GPR:$rd), (ins port4:$imm),
                  "INI\t$rd, $imm", []>;

// OUTI port, Rs  - Output to 4-bit port (uses different encoding via FormatRFunc)
// Note: This uses opcode 0xD with func=0x1 to distinguish from INI
def OUTI : FormatRFunc<0xD, 0x1, (outs), (ins GPRAll:$rd, GPRAll:$rs1),
                       "OUTI\t$rd, $rs1", []>;

// IN Rd, Rs1  - Input from port in register
def IN : FormatRFunc<0xD, 0x2, (outs GPR:$rd), (ins GPRAll:$rs1),
                     "IN\t$rd, $rs1", []>;

// OUT Rs1, Rd  - Output to port in register
def OUT : FormatRFunc<0xD, 0x3, (outs), (ins GPRAll:$rd, GPRAll:$rs1),
                      "OUT\t$rd, $rs1", []>;

} // hasSideEffects = true

//===----------------------------------------------------------------------===//
//  System Instructions (Opcode 0xE)
//===----------------------------------------------------------------------===//

// NOP - No operation
def NOP : FormatI<0xE, (outs), (ins), "NOP", []> {
  let rd = 0;
  let imm = 0;
}

// HALT - Halt processor
let hasSideEffects = true in
def HALT : FormatI<0xE, (outs), (ins), "HALT", []> {
  let rd = 1;
  let imm = 0;
}

// DI - Disable interrupts
let hasSideEffects = true, Defs = [FLAGS] in
def DI : FormatI<0xE, (outs), (ins), "DI", []> {
  let rd = 2;
  let imm = 0;
}

// EI - Enable interrupts
let hasSideEffects = true, Defs = [FLAGS] in
def EI : FormatI<0xE, (outs), (ins), "EI", []> {
  let rd = 3;
  let imm = 0;
}

// RETI - Return from interrupt
let isReturn = true, isBarrier = true, isTerminator = true in
def RETI : FormatI<0xE, (outs), (ins), "RETI", []> {
  let rd = 4;
  let imm = 0;
  let Defs = [FLAGS];
}

// SWI imm8 - Software interrupt
let hasSideEffects = true in
def SWI : FormatI<0xE, (outs), (ins uimm8:$imm), "SWI\t$imm", []> {
  let rd = 5;
}

// SCF - Set carry flag
let Defs = [FLAGS] in
def SCF : FormatI<0xE, (outs), (ins), "SCF", []> {
  let rd = 6;
  let imm = 0;
}

// CCF - Complement carry flag
let Defs = [FLAGS] in
def CCF : FormatI<0xE, (outs), (ins), "CCF", []> {
  let rd = 7;
  let imm = 0;
}

//===----------------------------------------------------------------------===//
//  Extended Instructions (Opcode 0xF - 32-bit)
//===----------------------------------------------------------------------===//

// ADDIX Rd, Rs, imm16  - Rd = Rs + imm16
let Defs = [FLAGS] in
def ADDIX : FormatX<0x0, (outs GPR:$rd), (ins GPRAll:$rs, imm16:$imm),
                    "ADDIX\t$rd, $rs, $imm", []>;

// SUBIX Rd, Rs, imm16  - Rd = Rs - imm16
let Defs = [FLAGS] in
def SUBIX : FormatX<0x1, (outs GPR:$rd), (ins GPRAll:$rs, imm16:$imm),
                    "SUBIX\t$rd, $rs, $imm", []>;

// ANDIX Rd, Rs, imm16  - Rd = Rs & imm16
let Defs = [FLAGS] in
def ANDIX : FormatX<0x2, (outs GPR:$rd), (ins GPRAll:$rs, imm16:$imm),
                    "ANDIX\t$rd, $rs, $imm", []>;

// ORIX Rd, Rs, imm16  - Rd = Rs | imm16
let Defs = [FLAGS] in
def ORIX : FormatX<0x3, (outs GPR:$rd), (ins GPRAll:$rs, imm16:$imm),
                   "ORIX\t$rd, $rs, $imm", []>;

// XORIX Rd, Rs, imm16  - Rd = Rs ^ imm16
let Defs = [FLAGS] in
def XORIX : FormatX<0x4, (outs GPR:$rd), (ins GPRAll:$rs, imm16:$imm),
                    "XORIX\t$rd, $rs, $imm", []>;

// LWX Rd, Rs, imm16  - Load word with 16-bit offset
let mayLoad = true, isCodeGenOnly = 1 in
def LWX : FormatX<0x5, (outs GPR:$rd), (ins GPRAll:$rs, imm16:$imm),
                  "LWX\t$rd, $imm($rs)", []>;

// SWX Rs, Rd, imm16  - Store word with 16-bit offset
let mayStore = true, isCodeGenOnly = 1 in
def SWX : FormatX<0x6, (outs), (ins GPRAll:$rs, GPR:$rd, imm16:$imm),
                  "SWX\t$rd, $imm($rs)", []>;

// LIX Rd, imm16  - Load 16-bit immediate
def LIX : FormatXNoRs<0x7, (outs GPR:$rd), (ins imm16:$imm),
                      "LIX\t$rd, $imm",
                      [(set GPR:$rd, imm:$imm)]>;

// JX addr16  - Absolute jump
let isBranch = true, isTerminator = true, isBarrier = true in
def JX : FormatXNoRs<0x8, (outs), (ins addr16:$imm),
                     "JX\t$imm", []> {
  let rd = 0;
}

// JALX addr16  - Absolute jump and link
// Caller-saved registers (R4-R11) are implicitly defined (clobbered) by calls
let isCall = true, Defs = [R1, R4, R5, R6, R7, R8, R9, R10, R11] in
def JALX : FormatXNoRs<0x9, (outs), (ins addr16:$imm),
                       "JALX\t$imm", []> {
  let rd = 0;
}

// CMPIX Rd, imm16  - Compare with extended immediate
let Defs = [FLAGS] in
def CMPIX : FormatXNoRs<0xA, (outs), (ins GPRAll:$rd, imm16:$imm),
                        "CMPIX\t$rd, $imm", []>;

// INX Rd, port8  - Input from 8-bit port
let hasSideEffects = true in
def INX : FormatXNoRs<0xB, (outs GPR:$rd), (ins port8:$imm),
                      "INX\t$rd, $imm", []>;

// OUTX port8, Rs  - Output to 8-bit port
let hasSideEffects = true in
def OUTX : FormatX<0xC, (outs), (ins port8:$imm, GPRAll:$rs),
                   "OUTX\t$imm, $rs", []> {
  let rd = 0;
}

// Variable shift amounts (imm16[3:0] is shift amount)
// Note: Patterns removed due to type mismatch - select via custom C++
let Defs = [FLAGS] in {
def SLLX : FormatX<0xD, (outs GPR:$rd), (ins GPRAll:$rs, uimm4:$imm),
                   "SLLX\t$rd, $rs, $imm", []>;

def SRLX : FormatX<0xE, (outs GPR:$rd), (ins GPRAll:$rs, uimm4:$imm),
                   "SRLX\t$rd, $rs, $imm", []>;

def SRAX : FormatX<0xF, (outs GPR:$rd), (ins GPRAll:$rs, uimm4:$imm),
                   "SRAX\t$rd, $rs, $imm", []>;
}

//===----------------------------------------------------------------------===//
//  SDNode definitions for patterns
//===----------------------------------------------------------------------===//

def SDT_CallSeqStart : SDCallSeqStart<[SDTCisVT<0, i16>, SDTCisVT<1, i16>]>;
def SDT_CallSeqEnd   : SDCallSeqEnd<[SDTCisVT<0, i16>, SDTCisVT<1, i16>]>;

def callseq_start : SDNode<"ISD::CALLSEQ_START", SDT_CallSeqStart,
                           [SDNPHasChain, SDNPOutGlue]>;
def callseq_end   : SDNode<"ISD::CALLSEQ_END", SDT_CallSeqEnd,
                           [SDNPHasChain, SDNPOptInGlue, SDNPOutGlue]>;

def retflag : SDNode<"SampoISD::RET", SDTNone,
                     [SDNPHasChain, SDNPOptInGlue, SDNPVariadic]>;

//===----------------------------------------------------------------------===//
//  Pseudo Instructions
//===----------------------------------------------------------------------===//

// Return pseudo (expands to JR RA)
let isReturn = true, isBarrier = true, isTerminator = true, Size = 2 in
def RET : SampoPseudo<(outs), (ins), "RET", [(retflag)]>;

// Call pseudo (expands to JALR or JALX)
let isCall = true, Defs = [R1, R4, R5, R6, R7, R8, R9, R10, R11], Size = 4 in
def CALL : SampoPseudo<(outs), (ins addr16:$target), "CALL\t$target", []>;

// Load immediate pseudo (selects LIX or ADDI based on value)
let Size = 4 in
def LI : SampoPseudo<(outs GPR:$rd), (ins imm16:$imm), "LI\t$rd, $imm", []>;

// Pseudo indirect branch for branch relaxation (expands to JX)
// This is used when a short branch is out of range
let isBranch = true, isTerminator = true, isBarrier = true, Size = 4 in
def PseudoJX : SampoPseudo<(outs), (ins brtarget:$target), "JX\t$target", []>;

// Frame pointer setup/restore pseudos (no code emitted, size = 0)
let Defs = [R2], Size = 0 in {
def ADJCALLSTACKDOWN : SampoPseudo<(outs), (ins i16imm:$amt, i16imm:$amt2),
                                   "# ADJCALLSTACKDOWN $amt",
                                   [(callseq_start timm:$amt, timm:$amt2)]>;
def ADJCALLSTACKUP : SampoPseudo<(outs), (ins i16imm:$amt1, i16imm:$amt2),
                                 "# ADJCALLSTACKUP $amt1",
                                 [(callseq_end timm:$amt1, timm:$amt2)]>;
}

//===----------------------------------------------------------------------===//
//  Additional Patterns
//===----------------------------------------------------------------------===//

// Zero register patterns
def : Pat<(i16 0), (i16 R0)>;

// MOV patterns
def : Pat<(i16 GPRAll:$src), (MOV GPRAll:$src)>;

// Small constant add patterns - ADDI patterns handled in instruction definition

// Larger constant patterns (use ADDIX)
def : Pat<(add GPRAll:$src, imm:$imm),
          (ADDIX GPRAll:$src, imm:$imm)>;
