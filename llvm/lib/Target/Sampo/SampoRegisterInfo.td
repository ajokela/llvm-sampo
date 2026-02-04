//===-- SampoRegisterInfo.td - Sampo Register defs ---------*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file describes the Sampo 16-bit RISC register file.
//
// Sampo has 16 general-purpose 16-bit registers:
//   R0  (ZERO) - Hardwired to zero, writes ignored
//   R1  (RA)   - Return address
//   R2  (SP)   - Stack pointer
//   R3  (GP)   - Global pointer (optional)
//   R4-R7 (A0-A3) - Arguments / return values
//   R8-R11 (T0-T3) - Temporaries (caller-saved)
//   R12-R15 (S0-S3) - Saved registers (callee-saved)
//
// R4-R11 have alternate shadow copies (R4'-R11') for fast context switching.
//
//===----------------------------------------------------------------------===//

//===----------------------------------------------------------------------===//
//  Register definitions
//===----------------------------------------------------------------------===//

class SampoReg<bits<5> num, string name, list<string> altNames = []>
    : Register<name>, DwarfRegNum<[num]> {
  let HWEncoding{4-0} = num;
  let Namespace = "Sampo";
  let AltNames = altNames;
}

// Physical registers
def R0  : SampoReg<0,  "R0",  ["ZERO"]>;  // Hardwired zero
def R1  : SampoReg<1,  "R1",  ["RA"]>;    // Return address
def R2  : SampoReg<2,  "R2",  ["SP"]>;    // Stack pointer
def R3  : SampoReg<3,  "R3",  ["GP"]>;    // Global pointer
def R4  : SampoReg<4,  "R4",  ["A0"]>;    // Arg 0 / Return value
def R5  : SampoReg<5,  "R5",  ["A1"]>;    // Arg 1 / Return value
def R6  : SampoReg<6,  "R6",  ["A2"]>;    // Arg 2
def R7  : SampoReg<7,  "R7",  ["A3"]>;    // Arg 3
def R8  : SampoReg<8,  "R8",  ["T0"]>;    // Temp (caller-saved)
def R9  : SampoReg<9,  "R9",  ["T1"]>;
def R10 : SampoReg<10, "R10", ["T2"]>;
def R11 : SampoReg<11, "R11", ["T3"]>;
def R12 : SampoReg<12, "R12", ["S0"]>;    // Saved (callee-saved)
def R13 : SampoReg<13, "R13", ["S1"]>;
def R14 : SampoReg<14, "R14", ["S2"]>;
def R15 : SampoReg<15, "R15", ["S3"]>;

// Program counter (not directly accessible, but needed for encoding)
def PC  : SampoReg<16, "PC">;

// Flags register (internal, not directly addressable)
def FLAGS : SampoReg<17, "FLAGS">;

//===----------------------------------------------------------------------===//
//  Flag pseudo-registers (for instruction patterns)
//===----------------------------------------------------------------------===//

def NF  : SampoReg<20, "NF">;   // Negative flag
def ZF  : SampoReg<21, "ZF">;   // Zero flag
def CF  : SampoReg<22, "CF">;   // Carry flag
def VF  : SampoReg<23, "VF">;   // Overflow flag
def HF  : SampoReg<24, "HF">;   // Half-carry flag
def IF  : SampoReg<25, "IF">;   // Interrupt enable flag

//===----------------------------------------------------------------------===//
//  Register classes
//===----------------------------------------------------------------------===//

class SampoRegClass<list<ValueType> regTypes, int alignment, dag regList>
     : RegisterClass<"Sampo", regTypes, alignment, regList>;

class SampoReg16Class<dag RegList>: SampoRegClass<[i16], 16, RegList>;
class SampoReg1Class<dag RegList>: SampoRegClass<[i1], 16, RegList> {
  let RegInfos = RegInfoByHwMode<[DefaultMode], [RegInfo<1, 16, 16>]>;
}

// All general purpose registers (excluding R0 since it's hardwired to zero)
// Order matters for allocation - put argument/temp registers first
def GPR : SampoReg16Class<
    (add R4, R5, R6, R7,           // Argument registers (caller-saved)
         R8, R9, R10, R11,         // Temporaries (caller-saved)
         R12, R13, R14, R15,       // Saved registers (callee-saved)
         R1, R3)>;                 // RA and GP

// GPR excluding stack pointer (for most operations)
def GPRnoSP : SampoReg16Class<
    (add R4, R5, R6, R7,
         R8, R9, R10, R11,
         R12, R13, R14, R15,
         R1, R3)>;

// GPR excluding zero register (all writable GPRs)
def GPRnoZero : SampoReg16Class<
    (add R4, R5, R6, R7,
         R8, R9, R10, R11,
         R12, R13, R14, R15,
         R1, R2, R3)>;

// All registers including R0 and SP (for instructions that can read R0)
def GPRAll : SampoReg16Class<
    (add R0, R1, R2, R3, R4, R5, R6, R7,
         R8, R9, R10, R11, R12, R13, R14, R15)>;

// Stack pointer only
def SPReg : SampoReg16Class<(add R2)>;

// Return address register only
def RAReg : SampoReg16Class<(add R1)>;

// Argument registers (for calling convention)
def ArgRegs : SampoReg16Class<(add R4, R5, R6, R7)>;

// Caller-saved registers (can be clobbered by calls)
def CallerSaved : SampoReg16Class<(add R4, R5, R6, R7, R8, R9, R10, R11)>;

// Callee-saved registers (must be preserved across calls)
def CalleeSaved : SampoReg16Class<(add R12, R13, R14, R15)>;

// Pointer registers (can hold addresses for load/store)
def PtrRegs : SampoReg16Class<
    (add R4, R5, R6, R7,
         R8, R9, R10, R11,
         R12, R13, R14, R15,
         R1, R2, R3)>;

//===----------------------------------------------------------------------===//
//  Flag register classes
//===----------------------------------------------------------------------===//

def FlagsReg : SampoRegClass<[i8], 8, (add FLAGS)>;

let isAllocatable = false in {
  def FlagBits : SampoReg1Class<(add NF, ZF, CF, VF, HF, IF)>;
}

// Carry flag class (for ADC, SBC, etc)
def CarryFlag : SampoReg1Class<(add CF)>;
def ZeroFlag : SampoReg1Class<(add ZF)>;

//===----------------------------------------------------------------------===//
//  Fake registers for multi-word values (i32 on 16-bit architecture)
//===----------------------------------------------------------------------===//

// Fake registers for multi-word values.
// Each fake register has the appropriate size to match its type.
// We provide multiple fake registers per size to handle multiple live values.
// Using register numbers 26-31 (which are not used by real hardware).
def Fake32_0 : SampoReg<26, "FAKE32_0">;
def Fake32_1 : SampoReg<27, "FAKE32_1">;
def Fake64_0 : SampoReg<28, "FAKE64_0">;
def Fake64_1 : SampoReg<29, "FAKE64_1">;
def Fake128_0 : SampoReg<30, "FAKE128_0">;
def Fake128_1 : SampoReg<31, "FAKE128_1">;

// Fake register classes for multi-word values.
// These use RegInfos to specify the correct size for each type.
// RegInfo<Size, SpillSize, SpillAlignment>
def Fakei32 : SampoRegClass<[i32], 16, (add Fake32_0, Fake32_1)> {
  let RegInfos = RegInfoByHwMode<[DefaultMode], [RegInfo<32, 32, 16>]>;
}
def Fakei64 : SampoRegClass<[i64], 16, (add Fake64_0, Fake64_1)> {
  let RegInfos = RegInfoByHwMode<[DefaultMode], [RegInfo<64, 64, 16>]>;
}
def Fakei128 : SampoRegClass<[i128], 16, (add Fake128_0, Fake128_1)> {
  let RegInfos = RegInfoByHwMode<[DefaultMode], [RegInfo<128, 128, 16>]>;
}
