//===-- SampoCallingConv.td - Calling Conventions Sampo ----*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This describes the calling conventions for the Sampo architecture.
//
// Sampo Calling Convention:
//
// Register usage:
//   R0  (ZERO) - Always zero
//   R1  (RA)   - Return address (caller-saved, but preserved for returns)
//   R2  (SP)   - Stack pointer (callee-saved)
//   R3  (GP)   - Global pointer (optional, callee-saved if used)
//   R4-R7 (A0-A3) - Arguments / first two return values (caller-saved)
//   R8-R11 (T0-T3) - Temporaries (caller-saved)
//   R12-R15 (S0-S3) - Saved registers (callee-saved)
//
// Arguments:
//   - First 4 arguments in R4-R7 (a0-a3)
//   - Additional arguments on stack (right to left)
//   - Stack arguments are 2-byte aligned
//
// Return values:
//   - 16-bit: R4 (a0)
//   - 32-bit: R4:R5 (a0:a1, R4 low, R5 high)
//
// Stack:
//   - Grows downward (toward lower addresses)
//   - SP points to last used word
//   - 2-byte alignment
//
//===----------------------------------------------------------------------===//

let Entry = 1 in {

// Sampo argument passing convention
def CC_Sampo : CallingConv<[
  // Promote i1 to i16
  CCIfType<[i1], CCPromoteToType<i16>>,

  // Promote i8 to i16
  CCIfType<[i8], CCPromoteToType<i16>>,

  // 16-bit values go in R4, R5, R6, R7 (a0-a3)
  CCIfType<[i16], CCAssignToReg<[R4, R5, R6, R7]>>,

  // Pointers (16-bit on Sampo) also go in R4-R7
  CCIfType<[iPTR], CCAssignToReg<[R4, R5, R6, R7]>>,

  // 32-bit values use two consecutive registers
  CCIfType<[i32], CCAssignToRegWithShadow<[R4, R6], [R5, R7]>>,

  // Remaining 16-bit values go on the stack, 2-byte aligned
  CCIfType<[i16], CCAssignToStack<2, 2>>,

  // Remaining pointers go on the stack
  CCIfType<[iPTR], CCAssignToStack<2, 2>>,

  // 32-bit values on stack
  CCIfType<[i32], CCAssignToStack<4, 2>>
]>;

// Sampo return value convention
def RetCC_Sampo : CallingConv<[
  // Promote i1 to i16
  CCIfType<[i1], CCPromoteToType<i16>>,

  // Promote i8 to i16
  CCIfType<[i8], CCPromoteToType<i16>>,

  // 16-bit returns in R4 (a0)
  CCIfType<[i16], CCAssignToReg<[R4]>>,

  // Pointer returns in R4
  CCIfType<[iPTR], CCAssignToReg<[R4]>>,

  // 32-bit returns in R4:R5 (a0:a1)
  CCIfType<[i32], CCAssignToRegWithShadow<[R4], [R5]>>
]>;

// Calling convention for variable arguments (all on stack)
def CC_Sampo_VarArg : CallingConv<[
  CCIfType<[i1], CCPromoteToType<i16>>,
  CCIfType<[i8], CCPromoteToType<i16>>,

  // All variable arguments are passed on the stack
  CCAssignToStack<2, 2>
]>;

} // Entry = 1

// Callee-saved registers: R12-R15 (S0-S3) and R2 (SP)
// SP is implicitly preserved; we list S0-S3 explicitly
def Sampo_CSR : CalleeSavedRegs<(add R12, R13, R14, R15)>;

// CSR mask for functions that need to preserve all GPRs (interrupt handlers)
def Sampo_Interrupt_CSR : CalleeSavedRegs<
    (add R1, R3, R4, R5, R6, R7, R8, R9, R10, R11, R12, R13, R14, R15)>;
