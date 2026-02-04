//===-- SampoISelLowering.cpp - Sampo DAG Lowering Implementation ---------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements the SampoTargetLowering class.
//
//===----------------------------------------------------------------------===//

#include "SampoISelLowering.h"
#include "SampoSubtarget.h"
#include "SampoTargetMachine.h"
#include "llvm/CodeGen/CallingConvLower.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/SelectionDAG.h"
#include "llvm/CodeGen/TargetLoweringObjectFileImpl.h"
#include "llvm/IR/Function.h"
#include "llvm/Support/ErrorHandling.h"

using namespace llvm;

#define DEBUG_TYPE "sampo-lower"

// Forward declare calling convention functions
namespace llvm {
bool CC_Sampo(unsigned ValNo, MVT ValVT, MVT LocVT,
              CCValAssign::LocInfo LocInfo, ISD::ArgFlagsTy ArgFlags,
              Type *OrigTy, CCState &State);
bool CC_Sampo_VarArg(unsigned ValNo, MVT ValVT, MVT LocVT,
                     CCValAssign::LocInfo LocInfo, ISD::ArgFlagsTy ArgFlags,
                     Type *OrigTy, CCState &State);
bool RetCC_Sampo(unsigned ValNo, MVT ValVT, MVT LocVT,
                 CCValAssign::LocInfo LocInfo, ISD::ArgFlagsTy ArgFlags,
                 Type *OrigTy, CCState &State);
} // namespace llvm

#include "SampoGenCallingConv.inc"

SampoTargetLowering::SampoTargetLowering(const SampoTargetMachine &TM,
                                         const SampoSubtarget &STI)
    : TargetLowering(TM, STI), STI(STI) {

  // Set up the register classes.
  addRegisterClass(MVT::i16, &Sampo::GPRRegClass);

  // Compute derived properties from the register classes.
  computeRegisterProperties(STI.getRegisterInfo());

  // Set scheduling preference
  setSchedulingPreference(Sched::RegPressure);

  // Set the stack pointer register
  setStackPointerRegisterToSaveRestore(Sampo::R2);

  // Sampo has i16 as the native type
  setBooleanContents(ZeroOrOneBooleanContent);

  // Custom lowering
  setOperationAction(ISD::GlobalAddress, MVT::i16, Custom);

  // We don't have these operations natively
  setOperationAction(ISD::ROTL, MVT::i16, Expand);
  setOperationAction(ISD::ROTR, MVT::i16, Expand);
  setOperationAction(ISD::SELECT, MVT::i16, Expand);
  setOperationAction(ISD::SELECT_CC, MVT::i16, Expand);
  setOperationAction(ISD::BR_CC, MVT::i16, Expand);
  setOperationAction(ISD::SETCC, MVT::i16, Expand);

  // Expand 32-bit operations
  setOperationAction(ISD::ADD, MVT::i32, Expand);
  setOperationAction(ISD::SUB, MVT::i32, Expand);
  setOperationAction(ISD::MUL, MVT::i32, Expand);
  setOperationAction(ISD::SDIV, MVT::i32, Expand);
  setOperationAction(ISD::UDIV, MVT::i32, Expand);
  setOperationAction(ISD::SREM, MVT::i32, Expand);
  setOperationAction(ISD::UREM, MVT::i32, Expand);
  setOperationAction(ISD::SHL, MVT::i32, Expand);
  setOperationAction(ISD::SRL, MVT::i32, Expand);
  setOperationAction(ISD::SRA, MVT::i32, Expand);
  setOperationAction(ISD::AND, MVT::i32, Expand);
  setOperationAction(ISD::OR, MVT::i32, Expand);
  setOperationAction(ISD::XOR, MVT::i32, Expand);

  // Sign/zero extension
  setOperationAction(ISD::SIGN_EXTEND_INREG, MVT::i8, Expand);
  setOperationAction(ISD::SIGN_EXTEND_INREG, MVT::i1, Expand);

  // Expand unsupported operations
  setOperationAction(ISD::SMUL_LOHI, MVT::i16, Expand);
  setOperationAction(ISD::UMUL_LOHI, MVT::i16, Expand);
  setOperationAction(ISD::MULHS, MVT::i16, Expand);
  setOperationAction(ISD::MULHU, MVT::i16, Expand);

  setOperationAction(ISD::CTTZ, MVT::i16, Expand);
  setOperationAction(ISD::CTLZ, MVT::i16, Expand);
  setOperationAction(ISD::CTPOP, MVT::i16, Expand);

  // We have BSWAP via SWAP instruction
  setOperationAction(ISD::BSWAP, MVT::i16, Legal);

  // Dynamic stack allocation not supported
  setOperationAction(ISD::DYNAMIC_STACKALLOC, MVT::i16, Expand);
  setOperationAction(ISD::STACKSAVE, MVT::Other, Expand);
  setOperationAction(ISD::STACKRESTORE, MVT::Other, Expand);

  // Atomic operations - expand them
  setOperationAction(ISD::ATOMIC_LOAD, MVT::i16, Expand);
  setOperationAction(ISD::ATOMIC_STORE, MVT::i16, Expand);

  // Minimum function alignment is 2 bytes (16-bit instructions)
  setMinFunctionAlignment(Align(2));
  setPrefFunctionAlignment(Align(2));
}

SDValue SampoTargetLowering::LowerOperation(SDValue Op,
                                            SelectionDAG &DAG) const {
  switch (Op.getOpcode()) {
  default:
    llvm_unreachable("Unexpected operation to lower");
  case ISD::GlobalAddress:
    return LowerGlobalAddress(Op, DAG);
  }
}

const char *SampoTargetLowering::getTargetNodeName(unsigned Opcode) const {
  switch (Opcode) {
  default:
    return nullptr;
  case SampoISD::RET:
    return "SampoISD::RET";
  case SampoISD::CALL:
    return "SampoISD::CALL";
  case SampoISD::Wrapper:
    return "SampoISD::Wrapper";
  case SampoISD::CMP:
    return "SampoISD::CMP";
  }
}

SDValue SampoTargetLowering::LowerGlobalAddress(SDValue Op,
                                                SelectionDAG &DAG) const {
  SDLoc DL(Op);
  EVT VT = Op.getValueType();
  GlobalAddressSDNode *GN = cast<GlobalAddressSDNode>(Op);
  const GlobalValue *GV = GN->getGlobal();
  int64_t Offset = GN->getOffset();

  SDValue Result = DAG.getTargetGlobalAddress(GV, DL, VT, Offset);
  return DAG.getNode(SampoISD::Wrapper, DL, VT, Result);
}

TargetLowering::ConstraintWeight
SampoTargetLowering::getSingleConstraintMatchWeight(
    AsmOperandInfo &info, const char *constraint) const {
  ConstraintWeight weight = CW_Invalid;
  Value *CallOperandVal = info.CallOperandVal;

  if (!CallOperandVal)
    return CW_Default;

  switch (*constraint) {
  default:
    weight = TargetLowering::getSingleConstraintMatchWeight(info, constraint);
    break;
  case 'r':
    if (CallOperandVal->getType()->isIntegerTy())
      weight = CW_Register;
    break;
  }

  return weight;
}

void SampoTargetLowering::LowerAsmOperandForConstraint(
    SDValue Op, StringRef Constraint, std::vector<SDValue> &Ops,
    SelectionDAG &DAG) const {
  SDValue Result;

  if (Constraint.size() == 1) {
    switch (Constraint[0]) {
    case 'I': // Signed 8-bit immediate
    case 'J': // Unsigned 8-bit immediate
    case 'K': // 16-bit immediate
      if (ConstantSDNode *C = dyn_cast<ConstantSDNode>(Op)) {
        int64_t Val = C->getSExtValue();
        bool Valid = false;

        if (Constraint[0] == 'I')
          Valid = (Val >= -128 && Val <= 127);
        else if (Constraint[0] == 'J')
          Valid = (Val >= 0 && Val <= 255);
        else if (Constraint[0] == 'K')
          Valid = (Val >= -32768 && Val <= 65535);

        if (Valid)
          Result = DAG.getTargetConstant(Val, SDLoc(Op), Op.getValueType());
      }
      break;
    default:
      break;
    }
  }

  if (Result.getNode()) {
    Ops.push_back(Result);
    return;
  }

  TargetLowering::LowerAsmOperandForConstraint(Op, Constraint, Ops, DAG);
}

TargetLowering::ConstraintType
SampoTargetLowering::getConstraintType(StringRef Constraint) const {
  if (Constraint.size() == 1) {
    switch (Constraint[0]) {
    case 'r':
      return C_RegisterClass;
    case 'I':
    case 'J':
    case 'K':
      return C_Immediate;
    default:
      break;
    }
  }
  return TargetLowering::getConstraintType(Constraint);
}

std::pair<unsigned, const TargetRegisterClass *>
SampoTargetLowering::getRegForInlineAsmConstraint(
    const TargetRegisterInfo *TRI, StringRef Constraint, MVT VT) const {
  if (Constraint.size() == 1) {
    switch (Constraint[0]) {
    case 'r':
      return std::make_pair(0U, &Sampo::GPRRegClass);
    default:
      break;
    }
  }
  return TargetLowering::getRegForInlineAsmConstraint(TRI, Constraint, VT);
}

bool SampoTargetLowering::isLegalAddressingMode(const DataLayout &DL,
                                                const AddrMode &AM, Type *Ty,
                                                unsigned AS,
                                                Instruction *I) const {
  // Only support base register addressing or base + small offset
  if (AM.BaseGV)
    return false;

  // No scale factor
  if (AM.Scale != 0)
    return false;

  // Offset must fit in 16 bits
  if (AM.BaseOffs < -32768 || AM.BaseOffs > 32767)
    return false;

  return true;
}

MachineBasicBlock *SampoTargetLowering::EmitInstrWithCustomInserter(
    MachineInstr &MI, MachineBasicBlock *BB) const {
  llvm_unreachable("Unexpected instruction for custom inserter");
}

SDValue SampoTargetLowering::LowerFormalArguments(
    SDValue Chain, CallingConv::ID CallConv, bool IsVarArg,
    const SmallVectorImpl<ISD::InputArg> &Ins, const SDLoc &DL,
    SelectionDAG &DAG, SmallVectorImpl<SDValue> &InVals) const {
  // GlobalISel handles argument lowering via SampoCallLowering
  llvm_unreachable("SelectionDAG argument lowering not implemented - using GlobalISel");
}

SDValue SampoTargetLowering::LowerCall(TargetLowering::CallLoweringInfo &CLI,
                                        SmallVectorImpl<SDValue> &InVals) const {
  // GlobalISel handles call lowering via SampoCallLowering
  llvm_unreachable("SelectionDAG call lowering not implemented - using GlobalISel");
}

SDValue SampoTargetLowering::LowerReturn(
    SDValue Chain, CallingConv::ID CallConv, bool IsVarArg,
    const SmallVectorImpl<ISD::OutputArg> &Outs,
    const SmallVectorImpl<SDValue> &OutVals, const SDLoc &DL,
    SelectionDAG &DAG) const {
  // GlobalISel handles return lowering via SampoCallLowering
  llvm_unreachable("SelectionDAG return lowering not implemented - using GlobalISel");
}
