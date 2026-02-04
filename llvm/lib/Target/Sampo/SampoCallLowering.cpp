//===-- SampoCallLowering.cpp - Call Lowering for GlobalISel --------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements the lowering of LLVM calls to machine code calls for
// GlobalISel.
//
//===----------------------------------------------------------------------===//

#include "SampoCallLowering.h"
#include "SampoISelLowering.h"
#include "SampoSubtarget.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/CodeGen/CallingConvLower.h"
#include "llvm/CodeGen/GlobalISel/MachineIRBuilder.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"

using namespace llvm;

SampoCallLowering::SampoCallLowering(const SampoTargetLowering &TLI)
    : CallLowering(&TLI) {}

bool SampoCallLowering::lowerReturn(MachineIRBuilder &MIRBuilder,
                                    const Value *Val, ArrayRef<Register> VRegs,
                                    FunctionLoweringInfo &FLI) const {
  MachineFunction &MF = MIRBuilder.getMF();
  MachineRegisterInfo &MRI = MF.getRegInfo();

  if (!Val) {
    // Void return
    MIRBuilder.buildInstr(Sampo::RET);
    return true;
  }

  // Flatten all return registers into a list
  SmallVector<Register, 8> RetRegs;
  for (Register Reg : VRegs) {
    if (Reg.isValid())
      RetRegs.push_back(Reg);
  }

  if (RetRegs.empty()) {
    // No actual return values
    MIRBuilder.buildInstr(Sampo::RET);
    return true;
  }

  // Return registers: R4-R11 (can return up to 8 words = 128 bits for large types)
  // Standard convention is R4-R7, but we extend to R8-R11 for 128-bit returns
  static const MCPhysReg ReturnRegs[] = {Sampo::R4, Sampo::R5, Sampo::R6, Sampo::R7,
                                          Sampo::R8, Sampo::R9, Sampo::R10, Sampo::R11};
  const unsigned NumRetRegs = std::size(ReturnRegs);

  // First, calculate total size needed and split any >16-bit values
  SmallVector<Register, 8> SplitRegs;
  for (Register RetReg : RetRegs) {
    LLT RetTy = MRI.getType(RetReg);
    unsigned RetBits = RetTy.getSizeInBits();

    if (RetBits <= 16) {
      // Already 16-bit or smaller
      SplitRegs.push_back(RetReg);
    } else if (RetBits == 32) {
      // Split 32-bit into two 16-bit
      auto Unmerge = MIRBuilder.buildUnmerge(LLT::scalar(16), RetReg);
      SplitRegs.push_back(Unmerge.getReg(0));
      SplitRegs.push_back(Unmerge.getReg(1));
    } else if (RetBits == 64) {
      // Split 64-bit into four 16-bit via intermediate 32-bit
      auto Unmerge32 = MIRBuilder.buildUnmerge(LLT::scalar(32), RetReg);
      auto UnmergeLo = MIRBuilder.buildUnmerge(LLT::scalar(16), Unmerge32.getReg(0));
      auto UnmergeHi = MIRBuilder.buildUnmerge(LLT::scalar(16), Unmerge32.getReg(1));
      SplitRegs.push_back(UnmergeLo.getReg(0));
      SplitRegs.push_back(UnmergeLo.getReg(1));
      SplitRegs.push_back(UnmergeHi.getReg(0));
      SplitRegs.push_back(UnmergeHi.getReg(1));
    } else {
      // Non-power-of-2 or large size - extend to next power of 2, then unmerge
      // Round up to nearest power of 2: 8, 16, 32, 64, or 128
      unsigned RoundedBits;
      if (RetBits <= 8)
        RoundedBits = 8;
      else if (RetBits <= 16)
        RoundedBits = 16;
      else if (RetBits <= 32)
        RoundedBits = 32;
      else if (RetBits <= 64)
        RoundedBits = 64;
      else
        RoundedBits = 128;

      // Extend the value to the rounded size if needed
      Register ExtReg = RetReg;
      if (RetBits != RoundedBits) {
        ExtReg = MRI.createGenericVirtualRegister(LLT::scalar(RoundedBits));
        MIRBuilder.buildAnyExt(ExtReg, RetReg);
      }

      unsigned NumParts = RoundedBits / 16;
      if (NumParts == 1) {
        SplitRegs.push_back(ExtReg);
      } else if (RoundedBits == 32) {
        auto Unmerge = MIRBuilder.buildUnmerge(LLT::scalar(16), ExtReg);
        SplitRegs.push_back(Unmerge.getReg(0));
        SplitRegs.push_back(Unmerge.getReg(1));
      } else if (RoundedBits == 64) {
        auto Unmerge32 = MIRBuilder.buildUnmerge(LLT::scalar(32), ExtReg);
        auto UnmergeLo = MIRBuilder.buildUnmerge(LLT::scalar(16), Unmerge32.getReg(0));
        auto UnmergeHi = MIRBuilder.buildUnmerge(LLT::scalar(16), Unmerge32.getReg(1));
        SplitRegs.push_back(UnmergeLo.getReg(0));
        SplitRegs.push_back(UnmergeLo.getReg(1));
        SplitRegs.push_back(UnmergeHi.getReg(0));
        SplitRegs.push_back(UnmergeHi.getReg(1));
      } else if (RoundedBits == 128) {
        auto Unmerge64 = MIRBuilder.buildUnmerge(LLT::scalar(64), ExtReg);
        auto Unmerge32Lo = MIRBuilder.buildUnmerge(LLT::scalar(32), Unmerge64.getReg(0));
        auto Unmerge32Hi = MIRBuilder.buildUnmerge(LLT::scalar(32), Unmerge64.getReg(1));
        auto UnmergeLo0 = MIRBuilder.buildUnmerge(LLT::scalar(16), Unmerge32Lo.getReg(0));
        auto UnmergeLo1 = MIRBuilder.buildUnmerge(LLT::scalar(16), Unmerge32Lo.getReg(1));
        auto UnmergeHi0 = MIRBuilder.buildUnmerge(LLT::scalar(16), Unmerge32Hi.getReg(0));
        auto UnmergeHi1 = MIRBuilder.buildUnmerge(LLT::scalar(16), Unmerge32Hi.getReg(1));
        SplitRegs.push_back(UnmergeLo0.getReg(0));
        SplitRegs.push_back(UnmergeLo0.getReg(1));
        SplitRegs.push_back(UnmergeLo1.getReg(0));
        SplitRegs.push_back(UnmergeLo1.getReg(1));
        SplitRegs.push_back(UnmergeHi0.getReg(0));
        SplitRegs.push_back(UnmergeHi0.getReg(1));
        SplitRegs.push_back(UnmergeHi1.getReg(0));
        SplitRegs.push_back(UnmergeHi1.getReg(1));
      } else {
        // 8-bit - just push directly
        SplitRegs.push_back(ExtReg);
      }
    }
  }

  // Check if we have enough return registers
  if (SplitRegs.size() > NumRetRegs) {
    // Too many return values - would need to use memory
    // For now, return false to indicate we can't handle this
    return false;
  }

  // First, copy values to return registers (must happen before RET)
  for (unsigned i = 0; i < SplitRegs.size(); ++i) {
    MIRBuilder.buildCopy(Register(ReturnRegs[i]), SplitRegs[i]);
  }

  // Then build the return instruction with implicit register uses
  auto RetInstr = MIRBuilder.buildInstr(Sampo::RET);
  for (unsigned i = 0; i < SplitRegs.size(); ++i) {
    RetInstr.addReg(ReturnRegs[i], RegState::Implicit);
  }

  return true;
}

bool SampoCallLowering::lowerFormalArguments(MachineIRBuilder &MIRBuilder,
                                             const Function &F,
                                             ArrayRef<ArrayRef<Register>> VRegs,
                                             FunctionLoweringInfo &FLI) const {
  MachineFunction &MF = MIRBuilder.getMF();
  MachineRegisterInfo &MRI = MF.getRegInfo();
  MachineBasicBlock &EntryMBB = MF.front();
  MachineFrameInfo &MFI = MF.getFrameInfo();

  // Argument registers: R4, R5, R6, R7 (a0-a3)
  static const MCPhysReg ArgRegs[] = {Sampo::R4, Sampo::R5, Sampo::R6,
                                      Sampo::R7};
  unsigned NumArgRegs = std::size(ArgRegs);

  unsigned RegIdx = 0;  // Index into ArgRegs, advances by 1 or 2 depending on type
  unsigned StackOffset = 0;  // Offset on stack for overflow args
  unsigned ArgIdx = 0;
  for (auto &Arg : F.args()) {
    if (ArgIdx >= VRegs.size())
      break;

    ArrayRef<Register> ArgVRegs = VRegs[ArgIdx];
    if (ArgVRegs.empty()) {
      ++ArgIdx;
      continue;
    }

    // Handle aggregates split into multiple VRegs (common for structs)
    // The IRTranslator splits struct { i16, i16 } into two 16-bit VRegs
    if (ArgVRegs.size() > 1) {
      // Multiple VRegs for this argument - handle each one individually
      for (unsigned i = 0; i < ArgVRegs.size(); ++i) {
        Register VReg = ArgVRegs[i];
        LLT ArgTy = MRI.getType(VReg);
        unsigned ArgSize = ArgTy.getSizeInBits();

        if (ArgSize <= 16) {
          // 16-bit or smaller value
          if (RegIdx < NumArgRegs) {
            MCPhysReg PhysReg = ArgRegs[RegIdx];
            EntryMBB.addLiveIn(PhysReg);
            MIRBuilder.buildCopy(VReg, Register(PhysReg));
            RegIdx++;
          } else {
            // From stack
            int FI = MFI.CreateFixedObject(2, StackOffset, /*IsImmutable=*/true);
            MachinePointerInfo PtrInfo = MachinePointerInfo::getFixedStack(MF, FI);
            MIRBuilder.buildLoad(VReg,
                                 MIRBuilder.buildFrameIndex(LLT::pointer(0, 16), FI).getReg(0),
                                 PtrInfo, Align(2));
            StackOffset += 2;
          }
        } else if (ArgSize == 32) {
          // 32-bit element within aggregate
          if (RegIdx + 1 < NumArgRegs) {
            MCPhysReg LoReg = ArgRegs[RegIdx];
            MCPhysReg HiReg = ArgRegs[RegIdx + 1];
            EntryMBB.addLiveIn(LoReg);
            EntryMBB.addLiveIn(HiReg);
            Register LoVReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
            Register HiVReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
            MIRBuilder.buildCopy(LoVReg, Register(LoReg));
            MIRBuilder.buildCopy(HiVReg, Register(HiReg));
            MIRBuilder.buildMergeValues(VReg, {LoVReg, HiVReg});
            RegIdx += 2;
          } else {
            // From stack (simplified - load both halves)
            Register LoVReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
            Register HiVReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
            int LoFI = MFI.CreateFixedObject(2, StackOffset, /*IsImmutable=*/true);
            MachinePointerInfo LoPtrInfo = MachinePointerInfo::getFixedStack(MF, LoFI);
            MIRBuilder.buildLoad(LoVReg,
                                 MIRBuilder.buildFrameIndex(LLT::pointer(0, 16), LoFI).getReg(0),
                                 LoPtrInfo, Align(2));
            StackOffset += 2;
            int HiFI = MFI.CreateFixedObject(2, StackOffset, /*IsImmutable=*/true);
            MachinePointerInfo HiPtrInfo = MachinePointerInfo::getFixedStack(MF, HiFI);
            MIRBuilder.buildLoad(HiVReg,
                                 MIRBuilder.buildFrameIndex(LLT::pointer(0, 16), HiFI).getReg(0),
                                 HiPtrInfo, Align(2));
            StackOffset += 2;
            MIRBuilder.buildMergeValues(VReg, {LoVReg, HiVReg});
          }
        }
      }
      ++ArgIdx;
      continue;
    }

    Register VReg = ArgVRegs[0];
    LLT ArgTy = MRI.getType(VReg);
    unsigned ArgSize = ArgTy.getSizeInBits();

    if (ArgSize == 32) {
      // 32-bit argument uses two consecutive registers or stack slots
      if (RegIdx + 1 < NumArgRegs) {
        // Both registers available
        MCPhysReg LoReg = ArgRegs[RegIdx];
        MCPhysReg HiReg = ArgRegs[RegIdx + 1];
        EntryMBB.addLiveIn(LoReg);
        EntryMBB.addLiveIn(HiReg);

        // Create temporary registers for the 16-bit halves
        Register LoVReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
        Register HiVReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
        MIRBuilder.buildCopy(LoVReg, Register(LoReg));
        MIRBuilder.buildCopy(HiVReg, Register(HiReg));

        // Merge into the 32-bit virtual register
        MIRBuilder.buildMergeValues(VReg, {LoVReg, HiVReg});
        RegIdx += 2;
      } else if (RegIdx < NumArgRegs) {
        // One register available, other half on stack
        MCPhysReg LoReg = ArgRegs[RegIdx];
        EntryMBB.addLiveIn(LoReg);

        Register LoVReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
        Register HiVReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
        MIRBuilder.buildCopy(LoVReg, Register(LoReg));

        // Load high half from stack
        int FI = MFI.CreateFixedObject(2, StackOffset, /*IsImmutable=*/true);
        MachinePointerInfo PtrInfo = MachinePointerInfo::getFixedStack(MF, FI);
        MIRBuilder.buildLoad(HiVReg,
                             MIRBuilder.buildFrameIndex(LLT::pointer(0, 16), FI).getReg(0),
                             PtrInfo, Align(2));
        StackOffset += 2;

        MIRBuilder.buildMergeValues(VReg, {LoVReg, HiVReg});
        RegIdx = NumArgRegs;  // All registers used
      } else {
        // Both halves on stack
        Register LoVReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
        Register HiVReg = MRI.createGenericVirtualRegister(LLT::scalar(16));

        int LoFI = MFI.CreateFixedObject(2, StackOffset, /*IsImmutable=*/true);
        MachinePointerInfo LoPtrInfo = MachinePointerInfo::getFixedStack(MF, LoFI);
        MIRBuilder.buildLoad(LoVReg,
                             MIRBuilder.buildFrameIndex(LLT::pointer(0, 16), LoFI).getReg(0),
                             LoPtrInfo, Align(2));
        StackOffset += 2;

        int HiFI = MFI.CreateFixedObject(2, StackOffset, /*IsImmutable=*/true);
        MachinePointerInfo HiPtrInfo = MachinePointerInfo::getFixedStack(MF, HiFI);
        MIRBuilder.buildLoad(HiVReg,
                             MIRBuilder.buildFrameIndex(LLT::pointer(0, 16), HiFI).getReg(0),
                             HiPtrInfo, Align(2));
        StackOffset += 2;

        MIRBuilder.buildMergeValues(VReg, {LoVReg, HiVReg});
      }
    } else if (ArgSize == 64) {
      // 64-bit argument uses four registers or stack slots
      Register Parts[4];
      for (unsigned i = 0; i < 4; ++i) {
        Parts[i] = MRI.createGenericVirtualRegister(LLT::scalar(16));
        if (RegIdx < NumArgRegs) {
          MCPhysReg PhysReg = ArgRegs[RegIdx];
          EntryMBB.addLiveIn(PhysReg);
          MIRBuilder.buildCopy(Parts[i], Register(PhysReg));
          RegIdx++;
        } else {
          int FI = MFI.CreateFixedObject(2, StackOffset, /*IsImmutable=*/true);
          MachinePointerInfo PtrInfo = MachinePointerInfo::getFixedStack(MF, FI);
          MIRBuilder.buildLoad(Parts[i],
                               MIRBuilder.buildFrameIndex(LLT::pointer(0, 16), FI).getReg(0),
                               PtrInfo, Align(2));
          StackOffset += 2;
        }
      }
      // Merge 4x16 -> 2x32 -> 64
      Register Lo32 = MRI.createGenericVirtualRegister(LLT::scalar(32));
      Register Hi32 = MRI.createGenericVirtualRegister(LLT::scalar(32));
      MIRBuilder.buildMergeValues(Lo32, {Parts[0], Parts[1]});
      MIRBuilder.buildMergeValues(Hi32, {Parts[2], Parts[3]});
      MIRBuilder.buildMergeValues(VReg, {Lo32, Hi32});
    } else if (ArgSize == 128) {
      // 128-bit argument uses eight registers/stack slots
      Register Parts[8];
      for (unsigned i = 0; i < 8; ++i) {
        Parts[i] = MRI.createGenericVirtualRegister(LLT::scalar(16));
        if (RegIdx < NumArgRegs) {
          MCPhysReg PhysReg = ArgRegs[RegIdx];
          EntryMBB.addLiveIn(PhysReg);
          MIRBuilder.buildCopy(Parts[i], Register(PhysReg));
          RegIdx++;
        } else {
          int FI = MFI.CreateFixedObject(2, StackOffset, /*IsImmutable=*/true);
          MachinePointerInfo PtrInfo = MachinePointerInfo::getFixedStack(MF, FI);
          MIRBuilder.buildLoad(Parts[i],
                               MIRBuilder.buildFrameIndex(LLT::pointer(0, 16), FI).getReg(0),
                               PtrInfo, Align(2));
          StackOffset += 2;
        }
      }
      // Merge 8x16 -> 4x32 -> 2x64 -> 128
      Register Lo32_0 = MRI.createGenericVirtualRegister(LLT::scalar(32));
      Register Lo32_1 = MRI.createGenericVirtualRegister(LLT::scalar(32));
      Register Hi32_0 = MRI.createGenericVirtualRegister(LLT::scalar(32));
      Register Hi32_1 = MRI.createGenericVirtualRegister(LLT::scalar(32));
      MIRBuilder.buildMergeValues(Lo32_0, {Parts[0], Parts[1]});
      MIRBuilder.buildMergeValues(Lo32_1, {Parts[2], Parts[3]});
      MIRBuilder.buildMergeValues(Hi32_0, {Parts[4], Parts[5]});
      MIRBuilder.buildMergeValues(Hi32_1, {Parts[6], Parts[7]});
      Register Lo64 = MRI.createGenericVirtualRegister(LLT::scalar(64));
      Register Hi64 = MRI.createGenericVirtualRegister(LLT::scalar(64));
      MIRBuilder.buildMergeValues(Lo64, {Lo32_0, Lo32_1});
      MIRBuilder.buildMergeValues(Hi64, {Hi32_0, Hi32_1});
      MIRBuilder.buildMergeValues(VReg, {Lo64, Hi64});
    } else {
      // 16-bit or smaller argument (also handles pointers)
      if (RegIdx < NumArgRegs) {
        MCPhysReg PhysReg = ArgRegs[RegIdx];
        EntryMBB.addLiveIn(PhysReg);
        MIRBuilder.buildCopy(VReg, Register(PhysReg));
        RegIdx += 1;
      } else {
        // Argument is on the stack
        int FI = MFI.CreateFixedObject(2, StackOffset, /*IsImmutable=*/true);
        MachinePointerInfo PtrInfo = MachinePointerInfo::getFixedStack(MF, FI);

        MIRBuilder.buildLoad(VReg,
                             MIRBuilder.buildFrameIndex(LLT::pointer(0, 16), FI).getReg(0),
                             PtrInfo, Align(2));
        StackOffset += 2;
      }
    }

    ++ArgIdx;
  }

  return true;
}

bool SampoCallLowering::lowerCall(MachineIRBuilder &MIRBuilder,
                                  CallLoweringInfo &Info) const {
  MachineFunction &MF = MIRBuilder.getMF();
  MachineRegisterInfo &MRI = MF.getRegInfo();

  // Argument registers: R4, R5, R6, R7 (a0-a3)
  static const MCPhysReg ArgRegs[] = {Sampo::R4, Sampo::R5, Sampo::R6,
                                      Sampo::R7};
  unsigned NumArgRegs = std::size(ArgRegs);

  // Copy arguments to their designated registers
  // Track which physical registers are used for arguments
  SmallVector<Register, 8> UsedArgRegs;
  unsigned RegIdx = 0;

  for (auto &Arg : Info.OrigArgs) {
    for (Register Reg : Arg.Regs) {
      LLT ArgTy = MRI.getType(Reg);
      unsigned ArgBits = ArgTy.getSizeInBits();

      if (ArgBits <= 16) {
        // 16-bit or smaller - use one register
        if (RegIdx < NumArgRegs) {
          MIRBuilder.buildCopy(Register(ArgRegs[RegIdx]), Reg);
          UsedArgRegs.push_back(ArgRegs[RegIdx]);
          RegIdx++;
        } else {
          // TODO: Push to stack
        }
      } else if (ArgBits == 32) {
        // 32-bit - split into two 16-bit registers
        if (RegIdx + 1 < NumArgRegs) {
          auto Unmerge = MIRBuilder.buildUnmerge(LLT::scalar(16), Reg);
          MIRBuilder.buildCopy(Register(ArgRegs[RegIdx]), Unmerge.getReg(0));
          MIRBuilder.buildCopy(Register(ArgRegs[RegIdx + 1]), Unmerge.getReg(1));
          UsedArgRegs.push_back(ArgRegs[RegIdx]);
          UsedArgRegs.push_back(ArgRegs[RegIdx + 1]);
          RegIdx += 2;
        } else {
          // TODO: Handle split between registers and stack
        }
      } else if (ArgBits == 64) {
        // 64-bit - split into four 16-bit registers
        if (RegIdx + 3 < NumArgRegs) {
          auto Unmerge32 = MIRBuilder.buildUnmerge(LLT::scalar(32), Reg);
          auto UnmergeLo = MIRBuilder.buildUnmerge(LLT::scalar(16), Unmerge32.getReg(0));
          auto UnmergeHi = MIRBuilder.buildUnmerge(LLT::scalar(16), Unmerge32.getReg(1));
          MIRBuilder.buildCopy(Register(ArgRegs[RegIdx]), UnmergeLo.getReg(0));
          MIRBuilder.buildCopy(Register(ArgRegs[RegIdx + 1]), UnmergeLo.getReg(1));
          MIRBuilder.buildCopy(Register(ArgRegs[RegIdx + 2]), UnmergeHi.getReg(0));
          MIRBuilder.buildCopy(Register(ArgRegs[RegIdx + 3]), UnmergeHi.getReg(1));
          UsedArgRegs.push_back(ArgRegs[RegIdx]);
          UsedArgRegs.push_back(ArgRegs[RegIdx + 1]);
          UsedArgRegs.push_back(ArgRegs[RegIdx + 2]);
          UsedArgRegs.push_back(ArgRegs[RegIdx + 3]);
          RegIdx += 4;
        } else {
          // TODO: Handle spilling to stack
        }
      }
    }
  }

  // Build the call instruction with implicit uses for argument registers
  // Note: R1 and caller-saved registers are implicitly defined in the TableGen
  // instruction definitions, so we don't add them as explicit operands
  MachineInstrBuilder CallMIB;
  if (Info.Callee.isReg()) {
    // Indirect call - JALR Rd, Rs1 where Rd=return addr dest (R1), Rs1=target
    CallMIB = MIRBuilder.buildInstr(Sampo::JALR)
        .addDef(Sampo::R1)
        .addReg(Info.Callee.getReg());
  } else {
    // Direct call - JALX uses a symbol/immediate as the target
    CallMIB = MIRBuilder.buildInstr(Sampo::JALX)
        .add(Info.Callee);
  }

  // Add implicit uses for all argument registers
  for (Register ArgReg : UsedArgRegs) {
    CallMIB.addUse(ArgReg, RegState::Implicit);
  }

  // Mark caller-saved registers as clobbered (implicit defs)
  // R4-R11 are caller-saved and may be modified by the callee
  CallMIB.addDef(Sampo::R4, RegState::Implicit | RegState::Dead);
  CallMIB.addDef(Sampo::R5, RegState::Implicit | RegState::Dead);
  CallMIB.addDef(Sampo::R6, RegState::Implicit | RegState::Dead);
  CallMIB.addDef(Sampo::R7, RegState::Implicit | RegState::Dead);
  CallMIB.addDef(Sampo::R8, RegState::Implicit | RegState::Dead);
  CallMIB.addDef(Sampo::R9, RegState::Implicit | RegState::Dead);
  CallMIB.addDef(Sampo::R10, RegState::Implicit | RegState::Dead);
  CallMIB.addDef(Sampo::R11, RegState::Implicit | RegState::Dead);

  // Copy return value(s) from R4, R5, R6, R7, ...
  // Handle both single return values and aggregate returns (multiple VRegs)
  static const MCPhysReg RetRegs[] = {Sampo::R4, Sampo::R5, Sampo::R6, Sampo::R7,
                                       Sampo::R8, Sampo::R9, Sampo::R10, Sampo::R11};
  const unsigned NumRetRegs = std::size(RetRegs);

  if (!Info.OrigRet.Ty->isVoidTy() && !Info.OrigRet.Regs.empty()) {
    // Handle aggregate returns - multiple VRegs in Info.OrigRet.Regs
    // Each VReg represents a component of the aggregate
    unsigned RetRegIdx = 0;
    for (Register RetVReg : Info.OrigRet.Regs) {
      LLT RetTy = MRI.getType(RetVReg);
      unsigned RetSize = RetTy.getSizeInBits();
      if (RetTy.isPointer())
        RetSize = 16;

      if (RetSize <= 16) {
        // 16-bit return value
        if (RetRegIdx >= NumRetRegs)
          return false;
        MIRBuilder.buildCopy(RetVReg, Register(RetRegs[RetRegIdx]));
        RetRegIdx++;
      } else if (RetSize == 32) {
        // 32-bit return value uses two registers
        if (RetRegIdx + 1 >= NumRetRegs)
          return false;
        Register LoVReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
        Register HiVReg = MRI.createGenericVirtualRegister(LLT::scalar(16));
        MIRBuilder.buildCopy(LoVReg, Register(RetRegs[RetRegIdx]));
        MIRBuilder.buildCopy(HiVReg, Register(RetRegs[RetRegIdx + 1]));
        MIRBuilder.buildMergeValues(RetVReg, {LoVReg, HiVReg});
        RetRegIdx += 2;
      } else if (RetSize == 64) {
        // 64-bit return value uses four registers
        if (RetRegIdx + 3 >= NumRetRegs)
          return false;
        Register Parts[4];
        for (unsigned i = 0; i < 4; ++i) {
          Parts[i] = MRI.createGenericVirtualRegister(LLT::scalar(16));
          MIRBuilder.buildCopy(Parts[i], Register(RetRegs[RetRegIdx + i]));
        }
        Register Lo32 = MRI.createGenericVirtualRegister(LLT::scalar(32));
        Register Hi32 = MRI.createGenericVirtualRegister(LLT::scalar(32));
        MIRBuilder.buildMergeValues(Lo32, {Parts[0], Parts[1]});
        MIRBuilder.buildMergeValues(Hi32, {Parts[2], Parts[3]});
        MIRBuilder.buildMergeValues(RetVReg, {Lo32, Hi32});
        RetRegIdx += 4;
      } else if (RetSize == 128) {
        // 128-bit return value uses eight registers
        if (RetRegIdx + 7 >= NumRetRegs)
          return false;
        Register Parts[8];
        for (unsigned i = 0; i < 8; ++i) {
          Parts[i] = MRI.createGenericVirtualRegister(LLT::scalar(16));
          MIRBuilder.buildCopy(Parts[i], Register(RetRegs[RetRegIdx + i]));
        }
        // Merge 8x16 -> 4x32 -> 2x64 -> 128
        Register Lo32_0 = MRI.createGenericVirtualRegister(LLT::scalar(32));
        Register Lo32_1 = MRI.createGenericVirtualRegister(LLT::scalar(32));
        Register Hi32_0 = MRI.createGenericVirtualRegister(LLT::scalar(32));
        Register Hi32_1 = MRI.createGenericVirtualRegister(LLT::scalar(32));
        MIRBuilder.buildMergeValues(Lo32_0, {Parts[0], Parts[1]});
        MIRBuilder.buildMergeValues(Lo32_1, {Parts[2], Parts[3]});
        MIRBuilder.buildMergeValues(Hi32_0, {Parts[4], Parts[5]});
        MIRBuilder.buildMergeValues(Hi32_1, {Parts[6], Parts[7]});
        Register Lo64 = MRI.createGenericVirtualRegister(LLT::scalar(64));
        Register Hi64 = MRI.createGenericVirtualRegister(LLT::scalar(64));
        MIRBuilder.buildMergeValues(Lo64, {Lo32_0, Lo32_1});
        MIRBuilder.buildMergeValues(Hi64, {Hi32_0, Hi32_1});
        MIRBuilder.buildMergeValues(RetVReg, {Lo64, Hi64});
        RetRegIdx += 8;
      } else {
        // Unsupported return size
        return false;
      }
    }
  }

  return true;
}
