//===-- SampoRegisterBanks.td - Sampo Register Banks -------*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file defines the register banks for GlobalISel's register bank
// allocator for the Sampo target.
//
// Sampo has a simple register model with all 16-bit GPRs in one bank.
//
//===----------------------------------------------------------------------===//

/// General purpose register bank - all 16-bit registers and their subclasses.
/// Also includes Fakei32, Fakei64, Fakei128 to support multi-word values.
def GPRRegBank : RegisterBank<"GPR", [GPR, GPRnoSP, GPRnoZero, GPRAll,
                                       SPReg, RAReg, ArgRegs, CallerSaved,
                                       CalleeSaved, PtrRegs,
                                       Fakei32, Fakei64, Fakei128]>;
