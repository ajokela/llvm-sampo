//===-- Sampo.td - Describe the Sampo Target Machine -------*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
// This is the top level entry point for the Sampo target.
//
// Sampo is a 16-bit RISC processor with:
// - 16 general-purpose 16-bit registers (R0-R15)
// - Fixed 16-bit and 32-bit instruction formats
// - Load/store architecture with Z80-compatible features
// - Port-based I/O
//===----------------------------------------------------------------------===//

//===----------------------------------------------------------------------===//
// Target-independent interfaces which we are implementing
//===----------------------------------------------------------------------===//

include "llvm/Target/Target.td"
include "llvm/Target/GlobalISel/Combine.td"
include "llvm/TableGen/SearchableTable.td"

//===----------------------------------------------------------------------===//
// Sampo subtarget features and processor definitions
//===----------------------------------------------------------------------===//

def FeatureMul : SubtargetFeature<"mul", "HasMul", "true",
                                   "Enable hardware multiply/divide">;

def FeatureBlockOps : SubtargetFeature<"blockops", "HasBlockOps", "true",
                                        "Enable block operations (LDIR, LDDR, etc.)">;

def FeatureAltRegs : SubtargetFeature<"altregs", "HasAltRegs", "true",
                                       "Enable alternate register set (EXX)">;

def : ProcessorModel<"sampo", NoSchedModel, [FeatureMul, FeatureBlockOps, FeatureAltRegs]>;
def : ProcessorModel<"sampo-minimal", NoSchedModel, []>;

//===----------------------------------------------------------------------===//
// Sampo supported processors
//===----------------------------------------------------------------------===//

def : ProcessorModel<"generic", NoSchedModel, [FeatureMul, FeatureBlockOps, FeatureAltRegs]>;

//===----------------------------------------------------------------------===//
// Register and instruction definitions
//===----------------------------------------------------------------------===//

include "SampoRegisterInfo.td"
include "SampoRegisterBanks.td"
include "SampoInstrInfo.td"
include "SampoCallingConv.td"

// Map pseudo instructions to use GPR as pointer class
defm : RemapAllTargetPseudoPointerOperands<GPR>;

//===----------------------------------------------------------------------===//
// Sampo target definition
//===----------------------------------------------------------------------===//

def SampoInstrInfo : InstrInfo {
  let guessInstructionProperties = 0;
}

def SampoAsmWriter : AsmWriter {
  string AsmWriterClassName = "InstPrinter";
  bit isMCAsmWriter = 1;
}

def SampoAsmParser : AsmParser {
  let ShouldEmitMatchRegisterAltName = 1;
  let ReportMultipleNearMisses = 0;
  string RegisterPrefix = "";
  string TokenizingCharacters = "#(),[]*!";
}

def SampoAsmParserVariant : AsmParserVariant {
  int Variant = 0;
  let Name = "generic";
}

//===----------------------------------------------------------------------===//
// Target Declaration
//===----------------------------------------------------------------------===//

def Sampo : Target {
  let InstructionSet         = SampoInstrInfo;
  let AssemblyWriters        = [SampoAsmWriter];
  let AllowRegisterRenaming  = 1;

  let AssemblyParsers        = [SampoAsmParser];
  let AssemblyParserVariants = [SampoAsmParserVariant];
}
