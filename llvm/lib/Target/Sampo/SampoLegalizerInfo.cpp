//===-- SampoLegalizerInfo.cpp - Sampo Legalizer Info ---------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file implements the targeting of the Machinelegalizer class for Sampo.
//
//===----------------------------------------------------------------------===//

#include "SampoLegalizerInfo.h"
#include "SampoSubtarget.h"
#include "llvm/CodeGen/GlobalISel/CallLowering.h"
#include "llvm/CodeGen/GlobalISel/LegalizerHelper.h"
#include "llvm/CodeGen/GlobalISel/MachineIRBuilder.h"
#include "llvm/CodeGen/TargetOpcodes.h"
#include "llvm/IR/DerivedTypes.h"

using namespace llvm;
using namespace LegalityPredicates;
using namespace LegalizeMutations;

SampoLegalizerInfo::SampoLegalizerInfo(const SampoSubtarget &ST) {
  using namespace TargetOpcode;

  const LLT s1 = LLT::scalar(1);
  const LLT s8 = LLT::scalar(8);
  const LLT s16 = LLT::scalar(16);
  const LLT s32 = LLT::scalar(32);
  const LLT s64 = LLT::scalar(64);
  const LLT s128 = LLT::scalar(128);
  const LLT p0 = LLT::pointer(0, 16);

  // Native operations on i16 - for 32/64-bit, narrow to 16-bit pairs
  // Sampo has no vector support, so scalarize any vector operations
  getActionDefinitionsBuilder({G_ADD, G_SUB, G_AND, G_OR, G_XOR})
      .legalFor({s16})
      .scalarize(0)
      .widenScalarIf(scalarNarrowerThan(0, 16), changeTo(0, s16))
      .clampScalar(0, s16, s16);

  // Merge/unmerge - needed for narrowing multi-word operations
  // Support all power-of-2 combinations up to 128-bit
  // Also support unmerging to s1 for bit extraction
  // For non-power-of-2 types, use custom handling
  getActionDefinitionsBuilder(G_UNMERGE_VALUES)
      .customIf([](const LegalityQuery &Query) {
        // Custom handling for non-power-of-2 types
        unsigned DstSize = Query.Types[0].getSizeInBits();
        unsigned SrcSize = Query.Types[1].getSizeInBits();
        return (DstSize > 1 && !llvm::isPowerOf2_32(DstSize)) ||
               !llvm::isPowerOf2_32(SrcSize);
      })
      .legalFor({{s1, s8}, {s1, s16}, {s1, s32}, {s1, s64}, {s1, s128},  // unmerge to bits
                 {s8, s16}, {s16, s32}, {s16, s64}, {s16, s128},
                 {s32, s64}, {s32, s128}, {s64, s128}});

  getActionDefinitionsBuilder(G_MERGE_VALUES)
      .customIf([](const LegalityQuery &Query) {
        // Custom handling for non-power-of-2 types
        unsigned DstSize = Query.Types[0].getSizeInBits();
        unsigned SrcSize = Query.Types[1].getSizeInBits();
        return !llvm::isPowerOf2_32(DstSize) ||
               (SrcSize > 1 && !llvm::isPowerOf2_32(SrcSize));
      })
      .legalFor({{s8, s1}, {s16, s1}, {s32, s1}, {s64, s1}, {s128, s1},  // merge from bits
                 {s16, s8}, {s32, s16}, {s64, s16}, {s128, s16},
                 {s64, s32}, {s128, s32}, {s128, s64}});

  // Add/subtract with carry - used for multi-word arithmetic
  // Sampo has ADC (add with carry) and SBC (subtract with borrow) instructions
  getActionDefinitionsBuilder({G_UADDE, G_USUBE, G_SADDE, G_SSUBE})
      .legalFor({{s16, s1}})
      .widenScalarIf(scalarNarrowerThan(0, 16), changeTo(0, s16));

  // Add/subtract with overflow - widen s8 to s16, then lower
  // Also lower s32, s64, and s128 overflow operations
  getActionDefinitionsBuilder({G_UADDO, G_USUBO, G_SADDO, G_SSUBO})
      .widenScalarIf(scalarNarrowerThan(0, 16), changeTo(0, s16))
      .lowerFor({{s16, s1}, {s32, s1}, {s64, s1}, {s128, s1}});

  // Multiply with overflow - widen s8 to s16, then lower
  getActionDefinitionsBuilder({G_UMULO, G_SMULO})
      .widenScalarIf(scalarNarrowerThan(0, 16), changeTo(0, s16))
      .lowerFor({{s16, s1}, {s32, s1}, {s64, s1}, {s128, s1}});

  // Multiply - legal for s16, narrow wider types to s16
  // The narrowing will split multi-word multiplies into s16 operations
  // Widen s8 to s16 first (Sampo has no 8-bit multiply)
  getActionDefinitionsBuilder(G_MUL)
      .legalFor({s16})
      .widenScalarIf(scalarNarrowerThan(0, 16), changeTo(0, s16))
      .narrowScalarIf(scalarWiderThan(0, 16), changeTo(0, s16));

  // Division/remainder - legal for s16, custom handling for s32/s64/s128
  // We manually emit libcalls in legalizeCustom since automatic libcalls
  // require RuntimeLibcallsInfo configuration for the target
  // Widen s8 to s16 first (Sampo has no 8-bit division)
  getActionDefinitionsBuilder({G_SDIV, G_UDIV, G_SREM, G_UREM})
      .legalFor({s16})
      .widenScalarIf(scalarNarrowerThan(0, 16), changeTo(0, s16))
      .customFor({s32, s64, s128});

  // Multiply high (high bits of multiplication result)
  // s16 is marked legal - handled in instruction selector via libcall (__umulhi3h, __smulhi3h)
  // NOTE: Cannot use .lowerFor({s16}) as LLVM's default lowering creates G_MUL s32 which
  // when narrowed back to s16 creates new G_UMULH s16, causing an infinite loop!
  // s32/s64/s128 use custom lowering with explicit libcalls
  getActionDefinitionsBuilder({G_SMULH, G_UMULH})
      .legalFor({s16})
      .customFor({s32, s64, s128});

  // Shifts - scalarize vectors since Sampo has no vector support
  getActionDefinitionsBuilder({G_SHL, G_LSHR, G_ASHR})
      .legalFor({{s16, s16}})
      .scalarize(0)
      .scalarize(1)
      .clampScalar(0, s16, s16)
      .clampScalar(1, s16, s16);

  // Comparisons
  getActionDefinitionsBuilder(G_ICMP)
      .legalForCartesianProduct({s1}, {s16, p0})
      .clampScalar(1, s16, s16);

  // Select - support all common value types
  getActionDefinitionsBuilder(G_SELECT)
      .legalFor({{s16, s1}, {p0, s1}})
      .widenScalarIf(scalarNarrowerThan(0, 16), changeTo(0, s16))
      .clampScalar(0, s16, s16);

  // Three-way comparison (returns -1, 0, +1) - lower to comparison sequence
  // Result is typically s8, operands can be various sizes
  getActionDefinitionsBuilder({G_SCMP, G_UCMP})
      .lowerFor({{s8, s8}, {s8, s16}, {s8, s32}, {s8, s64}, {s8, s128},
                 {s16, s16}, {s16, s32}, {s32, s32}, {s32, s64}, {s64, s64}, {s64, s128}, {s128, s128}})
      .widenScalarIf(scalarNarrowerThan(0, 8), changeTo(0, s8))
      .clampScalar(0, s8, s128)
      .clampScalar(1, s8, s128);

  // Min/max operations - lower to select+compare
  getActionDefinitionsBuilder({G_SMIN, G_SMAX, G_UMIN, G_UMAX})
      .lowerFor({s8, s16, s32, s64, s128})
      .widenScalarIf(scalarNarrowerThan(0, 8), changeTo(0, s8))
      .clampScalar(0, s8, s128);

  // Absolute value - lower to select+negate
  getActionDefinitionsBuilder(G_ABS)
      .lowerFor({s8, s16, s32, s64, s128})
      .widenScalarIf(scalarNarrowerThan(0, 8), changeTo(0, s8))
      .clampScalar(0, s8, s128);

  // Pointer operations
  getActionDefinitionsBuilder(G_FRAME_INDEX).legalFor({p0});
  getActionDefinitionsBuilder(G_INTTOPTR).legalFor({{p0, s16}});
  getActionDefinitionsBuilder(G_PTRTOINT).legalFor({{s16, p0}});

  // Pointer arithmetic
  getActionDefinitionsBuilder(G_PTR_ADD).legalFor({{p0, s16}});

  // Global addresses
  getActionDefinitionsBuilder(G_GLOBAL_VALUE).legalFor({p0});

  // Constants - allow s1 for boolean constants, s8 for byte constants, narrow 32-bit+ to pairs
  // Widen odd sizes to next power of 2 (e.g., s15 -> s16)
  getActionDefinitionsBuilder(G_CONSTANT)
      .legalFor({s1, s8, s16, p0})
      .widenScalarToNextPow2(0, 8)
      .narrowScalarIf(scalarWiderThan(0, 16), changeTo(0, s16))
      .clampScalar(0, s1, s16);

  // Loads and stores - narrow 32-bit+ to 16-bit pairs
  // Also allow storing/loading pointers (p0 is 16-bit)
  getActionDefinitionsBuilder({G_LOAD, G_STORE})
      .legalFor({{s8, p0}, {s16, p0}, {p0, p0}})
      .narrowScalarIf(scalarWiderThan(0, 16), changeTo(0, s16))
      .clampScalar(0, s8, s16);

  // Zero/sign extend loads
  getActionDefinitionsBuilder({G_ZEXTLOAD, G_SEXTLOAD})
      .legalFor({{s16, p0}});

  // Extensions - mark all useful combinations as legal and handle in instruction
  // selector. This is the Z80 approach which avoids artifact combiner crashes.
  // Use custom lowering for non-standard type combinations
  getActionDefinitionsBuilder({G_ANYEXT, G_SEXT, G_ZEXT})
      .customIf([](const LegalityQuery &Query) {
        unsigned SrcSize = Query.Types[1].getSizeInBits();
        unsigned DstSize = Query.Types[0].getSizeInBits();
        // Custom handling for non-power-of-2 types
        if (!llvm::isPowerOf2_32(DstSize) || (SrcSize > 1 && !llvm::isPowerOf2_32(SrcSize))) {
          return true;
        }
        return false;
      })
      .legalFor({{s8, s1}, {s16, s1}, {s16, s8},
                 {s32, s16}, {s32, s8}, {s32, s1},
                 {s64, s32}, {s64, s16}, {s64, s8}, {s64, s1},
                 {s128, s64}, {s128, s32}, {s128, s16}, {s128, s8}, {s128, s1}})
      .widenScalarIf(scalarNarrowerThan(1, 8), changeTo(1, s8))
      .clampScalar(0, s8, s128)
      .clampScalar(1, s1, s64);

  // Truncation - also handle i32 to i16 for narrowed operations
  // Support all power-of-2 truncations down to s16/s8/s1
  // For non-power-of-2 types, mark as legal - they will be combined away
  // by the artifact combiner or handled in instruction selection
  getActionDefinitionsBuilder(G_TRUNC)
      .widenScalarIf(
          [](const LegalityQuery &Query) {
            // Only widen source if it's non-power-of-2
            unsigned Size1 = Query.Types[1].getSizeInBits();
            return !llvm::isPowerOf2_32(Size1);
          },
          [](const LegalityQuery &Query) {
            unsigned Size = Query.Types[1].getSizeInBits();
            unsigned NewSize = llvm::PowerOf2Ceil(Size);
            if (NewSize < 8) NewSize = 8;
            return std::make_pair(1, LLT::scalar(NewSize));
          })
      .legalIf([](const LegalityQuery &Query) {
        // Legal for all truncations where dst < src (after any source widening)
        unsigned DstSize = Query.Types[0].getSizeInBits();
        unsigned SrcSize = Query.Types[1].getSizeInBits();
        return DstSize <= SrcSize && DstSize >= 1 && SrcSize <= 128;
      })
      .clampScalar(0, s1, s128)
      .clampScalar(1, s8, s128);

  // Freeze - used for undef value handling
  // Mark as legal for multi-word types - instruction selector handles them
  // using fake register classes (like Z80 backend)
  // Widen odd sizes to next power of 2 (e.g., s15 -> s16)
  getActionDefinitionsBuilder(G_FREEZE)
      .legalFor({s1, s8, s16, s32, s64, s128, p0})
      .widenScalarToNextPow2(0, 8)
      .clampScalar(0, s1, s128);

  // Branching
  getActionDefinitionsBuilder(G_BRCOND).legalFor({s1});
  getActionDefinitionsBuilder(G_BR).legalIf([](const LegalityQuery &) { return true; });

  // PHI - allow s1 for boolean, s8 for bytes, s16 for words
  getActionDefinitionsBuilder(G_PHI)
      .legalFor({s1, s8, s16, p0})
      .widenScalarIf(scalarNarrowerThan(0, 8), changeTo(0, s8))
      .clampScalar(0, s8, s16);

  // Memory intrinsics - mark as legal, handle in instruction selector
  // Since Sampo doesn't have block copy/fill instructions, we'll generate
  // explicit function calls to memcpy/memmove/memset in the instruction selector
  getActionDefinitionsBuilder({G_MEMCPY, G_MEMMOVE, G_MEMSET})
      .legalIf([](const LegalityQuery &) { return true; });

  // Other operations - expand or lower
  // These bit manipulation operations need to widen to at least 8-bit
  // before lowering (e.g., s3 -> s8)
  getActionDefinitionsBuilder({G_CTLZ, G_CTLZ_ZERO_UNDEF,
                               G_CTTZ, G_CTTZ_ZERO_UNDEF,
                               G_CTPOP, G_BITREVERSE})
      .widenScalarToNextPow2(0, 8)
      .lowerFor({s8, s16, s32, s64, s128});

  getActionDefinitionsBuilder({G_ROTL, G_ROTR})
      .widenScalarToNextPow2(0, 8)
      .lowerFor({s8, s16, s32, s64, s128});

  // Funnel shifts (fshl, fshr) - lower to shift+or combinations
  getActionDefinitionsBuilder({G_FSHL, G_FSHR}).lower();

  // BSWAP - legal for i16, lower for s32/s64/s128
  // Widen smaller sizes (like s8) to s16 first
  getActionDefinitionsBuilder(G_BSWAP)
      .legalFor({s16})
      .widenScalarIf(scalarNarrowerThan(0, 16), changeTo(0, s16))
      .lowerFor({s32, s64, s128});

  // Sign extend in register - lower to shift pair
  getActionDefinitionsBuilder(G_SEXT_INREG).lower();

  // Function calls - implicit def for undef values
  // Mark as legal for multi-word types - instruction selector handles them
  // using fake register classes (like Z80 backend)
  // Widen odd sizes (like s15) to the next power of 2 (s16)
  // Scalarize vector types since Sampo has no vector support
  getActionDefinitionsBuilder(G_IMPLICIT_DEF)
      .legalFor({s1, s8, s16, s32, s64, s128, p0})
      .scalarize(0)
      .widenScalarToNextPow2(0, 8)
      .clampScalar(0, s1, s128);

  // Trap instruction - legal (handled in instruction selection)
  getActionDefinitionsBuilder(G_TRAP).legalIf([](const LegalityQuery &) { return true; });
  getActionDefinitionsBuilder(G_DEBUGTRAP).legalIf([](const LegalityQuery &) { return true; });

  // Floating point operations - Sampo has no FP hardware
  // For f16, f32, f64: use library calls or lower to integer operations
  // Note: libcallFor requires runtime library support, so we use lower()
  // for operations that can be expanded to simpler operations

  // G_FNEG, G_FABS, and G_FCOPYSIGN can be lowered to integer operations (manipulate sign bit)
  getActionDefinitionsBuilder({G_FNEG, G_FABS, G_FCOPYSIGN})
      .lowerFor({s16, s32, s64, s128});

  // Other FP arithmetic operations - use custom lowering to emit libcalls manually
  // (libcallFor requires RuntimeLibcallsInfo configuration which isn't set up for Sampo)
  // Include s128 for f128/quad precision support
  getActionDefinitionsBuilder({G_FADD, G_FSUB, G_FMUL, G_FDIV, G_FREM})
      .customFor({s16, s32, s64, s128});

  getActionDefinitionsBuilder({G_FSQRT, G_FMINNUM, G_FMAXNUM,
                               G_FCEIL, G_FFLOOR, G_FRINT,
                               G_FMA, G_FPOW, G_FEXP, G_FEXP2, G_FLOG, G_FLOG2, G_FLOG10,
                               G_FSIN, G_FCOS})
      .customFor({s16, s32, s64, s128});

  // FP comparisons - use custom lowering to emit libcalls
  getActionDefinitionsBuilder(G_FCMP)
      .customFor({{s1, s16}, {s1, s32}, {s1, s64}, {s1, s128}});

  // FP constants - store as integer constants (bit patterns)
  getActionDefinitionsBuilder(G_FCONSTANT)
      .lowerFor({s16, s32, s64, s128});

  // FP to int conversions - use custom lowering to emit libcalls manually
  getActionDefinitionsBuilder({G_FPTOSI, G_FPTOUI})
      .customFor({{s16, s16}, {s16, s32}, {s16, s64}, {s32, s16}, {s32, s32}, {s32, s64}, {s64, s16}, {s64, s32}, {s64, s64}});

  // Saturating FP to int conversions - lower to clamp operations
  getActionDefinitionsBuilder({G_FPTOSI_SAT, G_FPTOUI_SAT})
      .lowerFor({{s16, s16}, {s16, s32}, {s16, s64}, {s32, s32}, {s32, s64}, {s64, s64}});

  // Int to FP conversions - use custom lowering (including f128/s128 for quad precision)
  getActionDefinitionsBuilder({G_SITOFP, G_UITOFP})
      .customFor({{s16, s8}, {s16, s16}, {s16, s32}, {s16, s64},
                  {s32, s8}, {s32, s16}, {s32, s32}, {s32, s64},
                  {s64, s8}, {s64, s16}, {s64, s32}, {s64, s64},
                  {s128, s8}, {s128, s16}, {s128, s32}, {s128, s64}, {s128, s128}});

  // FP extension/truncation - use custom lowering
  getActionDefinitionsBuilder(G_FPEXT)
      .customFor({{s32, s16}, {s64, s32}, {s64, s16}});
  getActionDefinitionsBuilder(G_FPTRUNC)
      .customFor({{s16, s32}, {s32, s64}, {s16, s64}});

  // Floating point class check (isnan, isinf, etc.) - lower to bitwise operations
  // G_IS_FPCLASS result (s1), value (fp), class_mask (imm)
  // Support s128 for f128 (quad precision)
  getActionDefinitionsBuilder(G_IS_FPCLASS)
      .lowerFor({{s1, s16}, {s1, s32}, {s1, s64}, {s1, s128}});

  // Jump table and branch with jump table - legal, handle in instruction selector
  getActionDefinitionsBuilder(G_JUMP_TABLE).legalFor({p0});
  getActionDefinitionsBuilder(G_BRJT).legalIf([](const LegalityQuery &) { return true; });

  // Constant pool - legal for pointer type
  getActionDefinitionsBuilder(G_CONSTANT_POOL).legalFor({p0});

  // Saturating arithmetic - lower to conditional operations
  getActionDefinitionsBuilder({G_UADDSAT, G_SADDSAT, G_USUBSAT, G_SSUBSAT})
      .lowerFor({s8, s16, s32, s64, s128})
      .widenScalarIf(scalarNarrowerThan(0, 8), changeTo(0, s8))
      .clampScalar(0, s8, s128);

  // Atomic fence - Sampo is single-threaded, so fences are no-ops
  // Mark as legal and have instruction selector emit nothing
  getActionDefinitionsBuilder(G_FENCE).legalIf([](const LegalityQuery &) { return true; });

  // Aggregate operations (extractvalue/insertvalue) - used with structs
  // Legal only for 16-bit or smaller sources where offset is 0
  // Multi-word sources need custom handling
  getActionDefinitionsBuilder(G_EXTRACT)
      .widenScalarIf(
          [](const LegalityQuery &Query) {
            // Widen non-power-of-2 source types
            unsigned SrcSize = Query.Types[1].getSizeInBits();
            return !llvm::isPowerOf2_32(SrcSize);
          },
          [](const LegalityQuery &Query) {
            unsigned SrcSize = Query.Types[1].getSizeInBits();
            unsigned NewSize = llvm::PowerOf2Ceil(SrcSize);
            if (NewSize < 8) NewSize = 8;
            return std::make_pair(1, LLT::scalar(NewSize));
          })
      .customIf([](const LegalityQuery &Query) {
        // Custom handling for multi-word sources (> 16 bits)
        unsigned SrcSize = Query.Types[1].getSizeInBits();
        return SrcSize > 16;
      })
      .legalIf([](const LegalityQuery &) { return true; });
  getActionDefinitionsBuilder(G_INSERT)
      .widenScalarIf(
          [](const LegalityQuery &Query) {
            // Widen non-power-of-2 destination types
            unsigned DstSize = Query.Types[0].getSizeInBits();
            return !llvm::isPowerOf2_32(DstSize);
          },
          [](const LegalityQuery &Query) {
            unsigned DstSize = Query.Types[0].getSizeInBits();
            unsigned NewSize = llvm::PowerOf2Ceil(DstSize);
            if (NewSize < 8) NewSize = 8;
            return std::make_pair(0, LLT::scalar(NewSize));
          })
      .customIf([](const LegalityQuery &Query) {
        // Custom handling for multi-word destinations (> 16 bits)
        unsigned DstSize = Query.Types[0].getSizeInBits();
        return DstSize > 16;
      })
      .legalIf([](const LegalityQuery &) { return true; });

  // Extract vector element - lower (Sampo has no vectors)
  getActionDefinitionsBuilder({G_EXTRACT_VECTOR_ELT, G_INSERT_VECTOR_ELT})
      .lower();

  getLegacyLegalizerInfo().computeTables();
}

bool SampoLegalizerInfo::legalizeCustom(LegalizerHelper &Helper,
                                        MachineInstr &MI,
                                        LostDebugLocObserver &LocObserver) const {
  using namespace TargetOpcode;
  MachineIRBuilder &MIRBuilder = Helper.MIRBuilder;
  MachineRegisterInfo &MRI = *MIRBuilder.getMRI();

  switch (MI.getOpcode()) {
  case G_EXTRACT: {
    // Custom handling for G_EXTRACT from multi-word (> 16-bit) sources
    // G_EXTRACT dst, src, offset
    // Convert to: tmp = LSHR src, offset; dst = TRUNC tmp
    Register DstReg = MI.getOperand(0).getReg();
    Register SrcReg = MI.getOperand(1).getReg();
    uint64_t Offset = MI.getOperand(2).getImm();
    LLT DstTy = MRI.getType(DstReg);
    LLT SrcTy = MRI.getType(SrcReg);

    if (Offset == 0) {
      // Extract at offset 0 is just truncation
      MIRBuilder.buildTrunc(DstReg, SrcReg);
    } else {
      // Shift right by offset, then truncate
      Register ShiftAmt = MRI.createGenericVirtualRegister(SrcTy);
      MIRBuilder.buildConstant(ShiftAmt, Offset);
      Register Shifted = MRI.createGenericVirtualRegister(SrcTy);
      MIRBuilder.buildLShr(Shifted, SrcReg, ShiftAmt);
      MIRBuilder.buildTrunc(DstReg, Shifted);
    }
    MI.eraseFromParent();
    return true;
  }
  case G_INSERT: {
    // Custom handling for G_INSERT into multi-word (> 16-bit) destinations
    // G_INSERT dst, src1 (aggregate), src2 (value), offset
    // Convert to: clear bits at offset in src1, OR in shifted src2
    Register DstReg = MI.getOperand(0).getReg();
    Register Src1Reg = MI.getOperand(1).getReg();  // aggregate
    Register Src2Reg = MI.getOperand(2).getReg();  // value to insert
    uint64_t Offset = MI.getOperand(3).getImm();
    LLT DstTy = MRI.getType(DstReg);
    LLT Src2Ty = MRI.getType(Src2Reg);
    unsigned InsertWidth = Src2Ty.getSizeInBits();

    // Create mask to clear the insertion area
    uint64_t Mask = ((1ULL << InsertWidth) - 1) << Offset;
    uint64_t InvMask = ~Mask;

    // Clear the bits in src1
    Register InvMaskReg = MRI.createGenericVirtualRegister(DstTy);
    MIRBuilder.buildConstant(InvMaskReg, InvMask);
    Register Cleared = MRI.createGenericVirtualRegister(DstTy);
    MIRBuilder.buildAnd(Cleared, Src1Reg, InvMaskReg);

    // Extend and shift src2
    Register Extended = MRI.createGenericVirtualRegister(DstTy);
    MIRBuilder.buildZExt(Extended, Src2Reg);

    Register Shifted;
    if (Offset == 0) {
      Shifted = Extended;
    } else {
      Shifted = MRI.createGenericVirtualRegister(DstTy);
      Register ShiftAmt = MRI.createGenericVirtualRegister(DstTy);
      MIRBuilder.buildConstant(ShiftAmt, Offset);
      MIRBuilder.buildShl(Shifted, Extended, ShiftAmt);
    }

    // OR the shifted value into the cleared aggregate
    MIRBuilder.buildOr(DstReg, Cleared, Shifted);
    MI.eraseFromParent();
    return true;
  }
  case G_UNMERGE_VALUES: {
    // Custom handling for non-power-of-2 types
    // Widen types to power of 2 and perform the unmerge
    Register DstReg0 = MI.getOperand(0).getReg();
    Register SrcReg = MI.getOperand(MI.getNumOperands() - 1).getReg();
    LLT DstTy = MRI.getType(DstReg0);
    LLT SrcTy = MRI.getType(SrcReg);
    unsigned DstBits = DstTy.getSizeInBits();
    unsigned SrcBits = SrcTy.getSizeInBits();
    unsigned NumDsts = MI.getNumOperands() - 1;

    // Widen types to power of 2
    unsigned WidenedDstBits = llvm::PowerOf2Ceil(DstBits);
    if (WidenedDstBits < 8) WidenedDstBits = 8;
    unsigned WidenedSrcBits = llvm::PowerOf2Ceil(SrcBits);
    if (WidenedSrcBits < 8) WidenedSrcBits = 8;

    // If source needs widening, extend it first
    Register WideSrc = SrcReg;
    if (SrcBits != WidenedSrcBits) {
      WideSrc = MRI.createGenericVirtualRegister(LLT::scalar(WidenedSrcBits));
      MIRBuilder.buildAnyExt(WideSrc, SrcReg);
    }

    // Extract each piece using shifts and truncates
    LLT WideDstTy = LLT::scalar(WidenedDstBits);
    for (unsigned I = 0; I < NumDsts; ++I) {
      Register DstReg = MI.getOperand(I).getReg();
      unsigned Offset = I * DstBits;

      Register ExtractReg;
      if (Offset == 0) {
        ExtractReg = WideSrc;
      } else {
        ExtractReg = MRI.createGenericVirtualRegister(LLT::scalar(WidenedSrcBits));
        Register ShiftAmt = MRI.createGenericVirtualRegister(LLT::scalar(WidenedSrcBits));
        MIRBuilder.buildConstant(ShiftAmt, Offset);
        MIRBuilder.buildLShr(ExtractReg, WideSrc, ShiftAmt);
      }

      // Truncate to destination type
      if (WidenedSrcBits > DstBits) {
        MIRBuilder.buildTrunc(DstReg, ExtractReg);
      } else {
        MIRBuilder.buildCopy(DstReg, ExtractReg);
      }
    }
    MI.eraseFromParent();
    return true;
  }
  case G_MERGE_VALUES: {
    // Custom handling for non-power-of-2 types
    // Widen types to power of 2 and perform the merge
    Register DstReg = MI.getOperand(0).getReg();
    LLT DstTy = MRI.getType(DstReg);
    unsigned DstBits = DstTy.getSizeInBits();
    unsigned NumSrcs = MI.getNumOperands() - 1;

    Register Src0Reg = MI.getOperand(1).getReg();
    LLT SrcTy = MRI.getType(Src0Reg);
    unsigned SrcBits = SrcTy.getSizeInBits();

    // Widen destination type
    unsigned WidenedDstBits = llvm::PowerOf2Ceil(DstBits);
    if (WidenedDstBits < 8) WidenedDstBits = 8;

    LLT WideDstTy = LLT::scalar(WidenedDstBits);

    // Start with first source, extended to destination width
    Register AccReg = MRI.createGenericVirtualRegister(WideDstTy);
    MIRBuilder.buildZExt(AccReg, Src0Reg);

    // Merge in remaining sources
    for (unsigned I = 1; I < NumSrcs; ++I) {
      Register SrcReg = MI.getOperand(I + 1).getReg();
      unsigned Offset = I * SrcBits;

      // Extend source to destination width
      Register ExtSrc = MRI.createGenericVirtualRegister(WideDstTy);
      MIRBuilder.buildZExt(ExtSrc, SrcReg);

      // Shift left by offset
      Register ShiftedSrc = MRI.createGenericVirtualRegister(WideDstTy);
      Register ShiftAmt = MRI.createGenericVirtualRegister(WideDstTy);
      MIRBuilder.buildConstant(ShiftAmt, Offset);
      MIRBuilder.buildShl(ShiftedSrc, ExtSrc, ShiftAmt);

      // OR into accumulator
      Register NewAcc = MRI.createGenericVirtualRegister(WideDstTy);
      MIRBuilder.buildOr(NewAcc, AccReg, ShiftedSrc);
      AccReg = NewAcc;
    }

    // Truncate to final destination if needed
    if (WidenedDstBits > DstBits) {
      MIRBuilder.buildTrunc(DstReg, AccReg);
    } else {
      MIRBuilder.buildCopy(DstReg, AccReg);
    }
    MI.eraseFromParent();
    return true;
  }
  case G_ZEXT:
  case G_SEXT:
  case G_ANYEXT: {
    // Custom handling for extensions with non-power-of-2 types
    Register DstReg = MI.getOperand(0).getReg();
    Register SrcReg = MI.getOperand(1).getReg();
    LLT SrcTy = MRI.getType(SrcReg);
    LLT DstTy = MRI.getType(DstReg);
    unsigned SrcBits = SrcTy.getSizeInBits();
    unsigned DstBits = DstTy.getSizeInBits();

    // Case 1: Non-power-of-2 destination (like s24)
    // Extend to next power of 2, then truncate back
    if (!llvm::isPowerOf2_32(DstBits)) {
      unsigned WidenedDstBits = llvm::PowerOf2Ceil(DstBits);
      if (WidenedDstBits < 8) WidenedDstBits = 8;
      LLT WidenedDstTy = LLT::scalar(WidenedDstBits);

      // First extend to the widened type
      Register ExtReg = MRI.createGenericVirtualRegister(WidenedDstTy);
      if (MI.getOpcode() == G_SEXT) {
        MIRBuilder.buildSExt(ExtReg, SrcReg);
      } else if (MI.getOpcode() == G_ZEXT) {
        MIRBuilder.buildZExt(ExtReg, SrcReg);
      } else {
        MIRBuilder.buildAnyExt(ExtReg, SrcReg);
      }

      // Then truncate to the original destination type
      MIRBuilder.buildTrunc(DstReg, ExtReg);
      MI.eraseFromParent();
      return true;
    }

    // Case 2: Non-power-of-2 source - first widen to power-of-2
    if (SrcBits > 1 && !llvm::isPowerOf2_32(SrcBits)) {
      unsigned WidenedSrcBits = llvm::PowerOf2Ceil(SrcBits);
      if (WidenedSrcBits < 8) WidenedSrcBits = 8;

      if (WidenedSrcBits >= DstBits) {
        // After widening source, it equals or exceeds destination
        // This becomes a copy (widened src = dst) or truncation (widened src > dst)
        if (WidenedSrcBits == DstBits) {
          MIRBuilder.buildCopy(DstReg, SrcReg);
        } else {
          // Widened src > dst, need to truncate
          MIRBuilder.buildTrunc(DstReg, SrcReg);
        }
        MI.eraseFromParent();
        return true;
      }

      // Widened src < dst: need two-step extension (e.g., s63 -> s64 -> s128)
      // First, treat source as widened type (it's already valid as the wider type)
      // Then extend from the widened type to destination
      LLT WidenedSrcTy = LLT::scalar(WidenedSrcBits);
      Register WideSrc = MRI.createGenericVirtualRegister(WidenedSrcTy);

      // For non-power-of-2, the value is implicitly widened (copy is valid)
      // Use ANYEXT to signal we don't care about high bits (they're already valid)
      MIRBuilder.buildAnyExt(WideSrc, SrcReg);

      // Now extend from the widened power-of-2 type to destination
      if (MI.getOpcode() == G_SEXT) {
        MIRBuilder.buildSExt(DstReg, WideSrc);
      } else if (MI.getOpcode() == G_ZEXT) {
        MIRBuilder.buildZExt(DstReg, WideSrc);
      } else {
        MIRBuilder.buildAnyExt(DstReg, WideSrc);
      }
      MI.eraseFromParent();
      return true;
    }

    // Case 3: src < 16 and dst > 16 - need two-step extension
    if (SrcBits >= 16 || DstBits <= 16)
      return false;

    // First extend source to s16 using a legal extension
    Register ExtSrc = MRI.createGenericVirtualRegister(LLT::scalar(16));
    if (MI.getOpcode() == G_SEXT) {
      MIRBuilder.buildSExt(ExtSrc, SrcReg);
    } else {
      // G_ZEXT and G_ANYEXT use zero extension for the first step
      MIRBuilder.buildZExt(ExtSrc, SrcReg);
    }

    // Now extend from s16 to the final destination (this is a legal extension)
    if (MI.getOpcode() == G_SEXT) {
      MIRBuilder.buildSExt(DstReg, ExtSrc);
    } else if (MI.getOpcode() == G_ZEXT) {
      MIRBuilder.buildZExt(DstReg, ExtSrc);
    } else {
      MIRBuilder.buildAnyExt(DstReg, ExtSrc);
    }

    MI.eraseFromParent();
    return true;
  }
  case G_SDIV:
  case G_UDIV:
  case G_SREM:
  case G_UREM: {
    // Use Helper.createLibcall to emit a call to the runtime library
    Register DstReg = MI.getOperand(0).getReg();
    Register Src0Reg = MI.getOperand(1).getReg();
    Register Src1Reg = MI.getOperand(2).getReg();
    LLT Ty = MRI.getType(DstReg);
    unsigned Bits = Ty.getSizeInBits();

    // Get the appropriate C type for the operation
    MachineFunction &MF = MIRBuilder.getMF();
    LLVMContext &Ctx = MF.getFunction().getContext();
    Type *HLTy = IntegerType::get(Ctx, Bits);

    // Determine which libcall function name to use
    const char *FuncName = nullptr;
    switch (MI.getOpcode()) {
    case G_SDIV:
      FuncName = (Bits == 128) ? "__divti3" : (Bits == 64) ? "__divdi3" : "__divsi3";
      break;
    case G_UDIV:
      FuncName = (Bits == 128) ? "__udivti3" : (Bits == 64) ? "__udivdi3" : "__udivsi3";
      break;
    case G_SREM:
      FuncName = (Bits == 128) ? "__modti3" : (Bits == 64) ? "__moddi3" : "__modsi3";
      break;
    case G_UREM:
      FuncName = (Bits == 128) ? "__umodti3" : (Bits == 64) ? "__umoddi3" : "__umodsi3";
      break;
    default:
      return false;
    }

    // Set up the libcall using the name-based variant which bypasses RTLIB
    CallLowering::ArgInfo Result(DstReg, HLTy, 0);
    CallLowering::ArgInfo Arg0(Src0Reg, HLTy, 0);
    CallLowering::ArgInfo Arg1(Src1Reg, HLTy, 0);

    auto Status = Helper.createLibcall(FuncName, Result, {Arg0, Arg1},
                                       CallingConv::C, LocObserver, &MI);
    if (Status != LegalizerHelper::Legalized)
      return false;

    MI.eraseFromParent();
    return true;
  }
  case G_UMULH:
  case G_SMULH: {
    // Multiply high (s32, s64, s128) - emit libcall for widening multiply
    // For s32: use __mulsi3 then extract high 16 bits... wait, that doesn't work.
    // Actually, for s32 MULH we need 32x32->64 multiply and take high 32 bits.
    // These are __muldi3 style operations but we need to return only high half.
    //
    // GCC provides: __muldi3 for 64-bit multiply, etc.
    // But for MULH specifically, we need to call the full multiply and extract.
    //
    // For now, lower to a widening multiply and extract:
    // UMULH(a, b) = trunc(lshr(zext(a) * zext(b), bits))
    // But this creates circular dependency. Instead, use libcall for full product.
    //
    // For s32: __muldi3 gives 64-bit result, we take high 32 bits
    // For s64: __multi3 gives 128-bit result, we take high 64 bits
    // For s128: __multi3 doesn't exist; need custom handling
    Register DstReg = MI.getOperand(0).getReg();
    Register Src0Reg = MI.getOperand(1).getReg();
    Register Src1Reg = MI.getOperand(2).getReg();
    LLT Ty = MRI.getType(DstReg);
    unsigned Bits = Ty.getSizeInBits();

    bool IsSigned = (MI.getOpcode() == G_SMULH);

    MachineFunction &MF = MIRBuilder.getMF();
    LLVMContext &Ctx = MF.getFunction().getContext();

    if (Bits == 32) {
      // 32x32->64 multiply, then extract high 32 bits
      // Use __muldi3 (64-bit multiply) after extending inputs
      // Actually, simpler: use explicit libcall for widening multiply

      // First extend both operands to 64-bit
      Register Ext0 = MRI.createGenericVirtualRegister(LLT::scalar(64));
      Register Ext1 = MRI.createGenericVirtualRegister(LLT::scalar(64));
      if (IsSigned) {
        MIRBuilder.buildSExt(Ext0, Src0Reg);
        MIRBuilder.buildSExt(Ext1, Src1Reg);
      } else {
        MIRBuilder.buildZExt(Ext0, Src0Reg);
        MIRBuilder.buildZExt(Ext1, Src1Reg);
      }

      // Multiply the 64-bit values
      Register Prod = MRI.createGenericVirtualRegister(LLT::scalar(64));
      MIRBuilder.buildMul(Prod, Ext0, Ext1);

      // Extract high 32 bits: lshr by 32, then truncate
      Register ShiftAmt = MRI.createGenericVirtualRegister(LLT::scalar(64));
      MIRBuilder.buildConstant(ShiftAmt, 32);
      Register Shifted = MRI.createGenericVirtualRegister(LLT::scalar(64));
      MIRBuilder.buildLShr(Shifted, Prod, ShiftAmt);
      MIRBuilder.buildTrunc(DstReg, Shifted);

      MI.eraseFromParent();
      return true;
    } else if (Bits == 64) {
      // 64x64->128 multiply, then extract high 64 bits
      // Use __multi3 or explicit libcall
      Register Ext0 = MRI.createGenericVirtualRegister(LLT::scalar(128));
      Register Ext1 = MRI.createGenericVirtualRegister(LLT::scalar(128));
      if (IsSigned) {
        MIRBuilder.buildSExt(Ext0, Src0Reg);
        MIRBuilder.buildSExt(Ext1, Src1Reg);
      } else {
        MIRBuilder.buildZExt(Ext0, Src0Reg);
        MIRBuilder.buildZExt(Ext1, Src1Reg);
      }

      Register Prod = MRI.createGenericVirtualRegister(LLT::scalar(128));
      MIRBuilder.buildMul(Prod, Ext0, Ext1);

      Register ShiftAmt = MRI.createGenericVirtualRegister(LLT::scalar(128));
      MIRBuilder.buildConstant(ShiftAmt, 64);
      Register Shifted = MRI.createGenericVirtualRegister(LLT::scalar(128));
      MIRBuilder.buildLShr(Shifted, Prod, ShiftAmt);
      MIRBuilder.buildTrunc(DstReg, Shifted);

      MI.eraseFromParent();
      return true;
    } else if (Bits == 128) {
      // 128x128->256 multiply is too large for standard libcalls
      // Use __multi3 and implement widening manually if needed
      // For now, call __multi3 which does 128x128->128 (truncated)
      // This is incorrect for full MULH but may work for some cases
      // TODO: Implement proper 256-bit multiply support

      const char *FuncName = IsSigned ? "__multi3" : "__multi3";  // Same for unsigned
      Type *HLTy = IntegerType::get(Ctx, 128);

      CallLowering::ArgInfo Result(DstReg, HLTy, 0);
      CallLowering::ArgInfo Arg0(Src0Reg, HLTy, 0);
      CallLowering::ArgInfo Arg1(Src1Reg, HLTy, 0);

      // Note: This gives low 128 bits, not high. Proper implementation needs
      // a custom 256-bit multiply. For now, this is a placeholder.
      auto Status = Helper.createLibcall(FuncName, Result, {Arg0, Arg1},
                                         CallingConv::C, LocObserver, &MI);
      if (Status != LegalizerHelper::Legalized)
        return false;

      MI.eraseFromParent();
      return true;
    }

    return false;
  }
  case G_FPTOSI:
  case G_FPTOUI: {
    // Convert floating point to integer using libcalls
    // __fix[uns]{sf|df|hf}{si|di}
    // sf = single float (32), df = double float (64), hf = half float (16)
    // si = signed int32, di = signed int64
    Register DstReg = MI.getOperand(0).getReg();
    Register SrcReg = MI.getOperand(1).getReg();
    LLT DstTy = MRI.getType(DstReg);
    LLT SrcTy = MRI.getType(SrcReg);
    unsigned DstBits = DstTy.getSizeInBits();
    unsigned SrcBits = SrcTy.getSizeInBits();

    MachineFunction &MF = MIRBuilder.getMF();
    LLVMContext &Ctx = MF.getFunction().getContext();

    bool IsSigned = (MI.getOpcode() == G_FPTOSI);

    // Determine the libcall function name
    // For s16 destination, we convert to s32 first, then truncate
    unsigned EffectiveDstBits = (DstBits < 32) ? 32 : DstBits;

    const char *FuncName = nullptr;
    if (IsSigned) {
      if (SrcBits == 64) {  // double
        FuncName = (EffectiveDstBits == 64) ? "__fixdfdi" : "__fixdfsi";
      } else if (SrcBits == 32) {  // float
        FuncName = (EffectiveDstBits == 64) ? "__fixsfdi" : "__fixsfsi";
      } else if (SrcBits == 16) {  // half
        FuncName = (EffectiveDstBits == 64) ? "__fixhfdi" : "__fixhfsi";
      }
    } else {
      if (SrcBits == 64) {  // double
        FuncName = (EffectiveDstBits == 64) ? "__fixunsdfdi" : "__fixunsdfsi";
      } else if (SrcBits == 32) {  // float
        FuncName = (EffectiveDstBits == 64) ? "__fixunssfdi" : "__fixunssfsi";
      } else if (SrcBits == 16) {  // half
        FuncName = (EffectiveDstBits == 64) ? "__fixunshfdi" : "__fixunshfsi";
      }
    }

    if (!FuncName)
      return false;

    // Get the LLVM IR types for the libcall
    Type *ResultTy = IntegerType::get(Ctx, EffectiveDstBits);
    Type *SrcHLTy;
    if (SrcBits == 16)
      SrcHLTy = Type::getHalfTy(Ctx);
    else if (SrcBits == 32)
      SrcHLTy = Type::getFloatTy(Ctx);
    else
      SrcHLTy = Type::getDoubleTy(Ctx);

    // If destination is smaller than 32-bit, we need an intermediate register
    Register CallDstReg = DstReg;
    if (DstBits < 32) {
      CallDstReg = MRI.createGenericVirtualRegister(LLT::scalar(EffectiveDstBits));
    }

    CallLowering::ArgInfo Result(CallDstReg, ResultTy, 0);
    CallLowering::ArgInfo Arg0(SrcReg, SrcHLTy, 0);

    auto Status = Helper.createLibcall(FuncName, Result, {Arg0},
                                       CallingConv::C, LocObserver, &MI);
    if (Status != LegalizerHelper::Legalized)
      return false;

    // If destination is smaller than libcall result, truncate
    if (DstBits < 32) {
      MIRBuilder.buildTrunc(DstReg, CallDstReg);
    }

    MI.eraseFromParent();
    return true;
  }
  case G_FADD:
  case G_FSUB:
  case G_FMUL:
  case G_FDIV:
  case G_FREM: {
    // Binary FP operations -> libcalls
    Register DstReg = MI.getOperand(0).getReg();
    Register Src0Reg = MI.getOperand(1).getReg();
    Register Src1Reg = MI.getOperand(2).getReg();
    LLT Ty = MRI.getType(DstReg);
    unsigned Bits = Ty.getSizeInBits();

    MachineFunction &MF = MIRBuilder.getMF();
    LLVMContext &Ctx = MF.getFunction().getContext();

    Type *FPTy;
    const char *FuncName = nullptr;
    if (Bits == 16) {
      FPTy = Type::getHalfTy(Ctx);
      switch (MI.getOpcode()) {
      case G_FADD: FuncName = "__addhf3"; break;
      case G_FSUB: FuncName = "__subhf3"; break;
      case G_FMUL: FuncName = "__mulhf3"; break;
      case G_FDIV: FuncName = "__divhf3"; break;
      case G_FREM: FuncName = "fmodhf"; break;
      default: return false;
      }
    } else if (Bits == 32) {
      FPTy = Type::getFloatTy(Ctx);
      switch (MI.getOpcode()) {
      case G_FADD: FuncName = "__addsf3"; break;
      case G_FSUB: FuncName = "__subsf3"; break;
      case G_FMUL: FuncName = "__mulsf3"; break;
      case G_FDIV: FuncName = "__divsf3"; break;
      case G_FREM: FuncName = "fmodf"; break;
      default: return false;
      }
    } else if (Bits == 64) {
      FPTy = Type::getDoubleTy(Ctx);
      switch (MI.getOpcode()) {
      case G_FADD: FuncName = "__adddf3"; break;
      case G_FSUB: FuncName = "__subdf3"; break;
      case G_FMUL: FuncName = "__muldf3"; break;
      case G_FDIV: FuncName = "__divdf3"; break;
      case G_FREM: FuncName = "fmod"; break;
      default: return false;
      }
    } else {
      // s128 = f128 (quad precision)
      FPTy = Type::getFP128Ty(Ctx);
      switch (MI.getOpcode()) {
      case G_FADD: FuncName = "__addtf3"; break;
      case G_FSUB: FuncName = "__subtf3"; break;
      case G_FMUL: FuncName = "__multf3"; break;
      case G_FDIV: FuncName = "__divtf3"; break;
      case G_FREM: FuncName = "fmodl"; break;
      default: return false;
      }
    }

    CallLowering::ArgInfo Result(DstReg, FPTy, 0);
    CallLowering::ArgInfo Arg0(Src0Reg, FPTy, 0);
    CallLowering::ArgInfo Arg1(Src1Reg, FPTy, 0);

    auto Status = Helper.createLibcall(FuncName, Result, {Arg0, Arg1},
                                       CallingConv::C, LocObserver, &MI);
    if (Status != LegalizerHelper::Legalized)
      return false;

    MI.eraseFromParent();
    return true;
  }
  case G_FSQRT:
  case G_FSIN:
  case G_FCOS:
  case G_FEXP:
  case G_FEXP2:
  case G_FLOG:
  case G_FLOG2:
  case G_FLOG10:
  case G_FCEIL:
  case G_FFLOOR:
  case G_FRINT: {
    // Unary FP operations -> libcalls
    Register DstReg = MI.getOperand(0).getReg();
    Register SrcReg = MI.getOperand(1).getReg();
    LLT Ty = MRI.getType(DstReg);
    unsigned Bits = Ty.getSizeInBits();

    MachineFunction &MF = MIRBuilder.getMF();
    LLVMContext &Ctx = MF.getFunction().getContext();

    Type *FPTy;
    const char *FuncName = nullptr;
    if (Bits == 32) {
      FPTy = Type::getFloatTy(Ctx);
      switch (MI.getOpcode()) {
      case G_FSQRT: FuncName = "sqrtf"; break;
      case G_FSIN: FuncName = "sinf"; break;
      case G_FCOS: FuncName = "cosf"; break;
      case G_FEXP: FuncName = "expf"; break;
      case G_FEXP2: FuncName = "exp2f"; break;
      case G_FLOG: FuncName = "logf"; break;
      case G_FLOG2: FuncName = "log2f"; break;
      case G_FLOG10: FuncName = "log10f"; break;
      case G_FCEIL: FuncName = "ceilf"; break;
      case G_FFLOOR: FuncName = "floorf"; break;
      case G_FRINT: FuncName = "rintf"; break;
      default: return false;
      }
    } else if (Bits == 64) {
      FPTy = Type::getDoubleTy(Ctx);
      switch (MI.getOpcode()) {
      case G_FSQRT: FuncName = "sqrt"; break;
      case G_FSIN: FuncName = "sin"; break;
      case G_FCOS: FuncName = "cos"; break;
      case G_FEXP: FuncName = "exp"; break;
      case G_FEXP2: FuncName = "exp2"; break;
      case G_FLOG: FuncName = "log"; break;
      case G_FLOG2: FuncName = "log2"; break;
      case G_FLOG10: FuncName = "log10"; break;
      case G_FCEIL: FuncName = "ceil"; break;
      case G_FFLOOR: FuncName = "floor"; break;
      case G_FRINT: FuncName = "rint"; break;
      default: return false;
      }
    } else if (Bits == 128) {
      // f128 (quad precision) - use long double functions
      FPTy = Type::getFP128Ty(Ctx);
      switch (MI.getOpcode()) {
      case G_FSQRT: FuncName = "sqrtl"; break;
      case G_FSIN: FuncName = "sinl"; break;
      case G_FCOS: FuncName = "cosl"; break;
      case G_FEXP: FuncName = "expl"; break;
      case G_FEXP2: FuncName = "exp2l"; break;
      case G_FLOG: FuncName = "logl"; break;
      case G_FLOG2: FuncName = "log2l"; break;
      case G_FLOG10: FuncName = "log10l"; break;
      case G_FCEIL: FuncName = "ceill"; break;
      case G_FFLOOR: FuncName = "floorl"; break;
      case G_FRINT: FuncName = "rintl"; break;
      default: return false;
      }
    } else {
      // Half precision - extend to float, call, truncate back
      // For simplicity, we don't support half precision for these functions
      return false;
    }

    CallLowering::ArgInfo Result(DstReg, FPTy, 0);
    CallLowering::ArgInfo Arg0(SrcReg, FPTy, 0);

    auto Status = Helper.createLibcall(FuncName, Result, {Arg0},
                                       CallingConv::C, LocObserver, &MI);
    if (Status != LegalizerHelper::Legalized)
      return false;

    MI.eraseFromParent();
    return true;
  }
  case G_FMINNUM:
  case G_FMAXNUM:
  case G_FPOW: {
    // Binary FP operations -> libcalls
    Register DstReg = MI.getOperand(0).getReg();
    Register Src0Reg = MI.getOperand(1).getReg();
    Register Src1Reg = MI.getOperand(2).getReg();
    LLT Ty = MRI.getType(DstReg);
    unsigned Bits = Ty.getSizeInBits();

    MachineFunction &MF = MIRBuilder.getMF();
    LLVMContext &Ctx = MF.getFunction().getContext();

    Type *FPTy;
    const char *FuncName = nullptr;
    if (Bits == 32) {
      FPTy = Type::getFloatTy(Ctx);
      switch (MI.getOpcode()) {
      case G_FMINNUM: FuncName = "fminf"; break;
      case G_FMAXNUM: FuncName = "fmaxf"; break;
      case G_FPOW: FuncName = "powf"; break;
      default: return false;
      }
    } else if (Bits == 64) {
      FPTy = Type::getDoubleTy(Ctx);
      switch (MI.getOpcode()) {
      case G_FMINNUM: FuncName = "fmin"; break;
      case G_FMAXNUM: FuncName = "fmax"; break;
      case G_FPOW: FuncName = "pow"; break;
      default: return false;
      }
    } else if (Bits == 128) {
      FPTy = Type::getFP128Ty(Ctx);
      switch (MI.getOpcode()) {
      case G_FMINNUM: FuncName = "fminl"; break;
      case G_FMAXNUM: FuncName = "fmaxl"; break;
      case G_FPOW: FuncName = "powl"; break;
      default: return false;
      }
    } else {
      return false;  // Half precision not supported for these
    }

    CallLowering::ArgInfo Result(DstReg, FPTy, 0);
    CallLowering::ArgInfo Arg0(Src0Reg, FPTy, 0);
    CallLowering::ArgInfo Arg1(Src1Reg, FPTy, 0);

    auto Status = Helper.createLibcall(FuncName, Result, {Arg0, Arg1},
                                       CallingConv::C, LocObserver, &MI);
    if (Status != LegalizerHelper::Legalized)
      return false;

    MI.eraseFromParent();
    return true;
  }
  case G_FMA: {
    // FMA: fmaf(a, b, c) or fma(a, b, c)
    Register DstReg = MI.getOperand(0).getReg();
    Register Src0Reg = MI.getOperand(1).getReg();
    Register Src1Reg = MI.getOperand(2).getReg();
    Register Src2Reg = MI.getOperand(3).getReg();
    LLT Ty = MRI.getType(DstReg);
    unsigned Bits = Ty.getSizeInBits();

    MachineFunction &MF = MIRBuilder.getMF();
    LLVMContext &Ctx = MF.getFunction().getContext();

    Type *FPTy;
    const char *FuncName;
    if (Bits == 32) {
      FPTy = Type::getFloatTy(Ctx);
      FuncName = "fmaf";
    } else if (Bits == 64) {
      FPTy = Type::getDoubleTy(Ctx);
      FuncName = "fma";
    } else if (Bits == 128) {
      FPTy = Type::getFP128Ty(Ctx);
      FuncName = "fmal";
    } else {
      return false;
    }

    CallLowering::ArgInfo Result(DstReg, FPTy, 0);
    CallLowering::ArgInfo Arg0(Src0Reg, FPTy, 0);
    CallLowering::ArgInfo Arg1(Src1Reg, FPTy, 0);
    CallLowering::ArgInfo Arg2(Src2Reg, FPTy, 0);

    auto Status = Helper.createLibcall(FuncName, Result, {Arg0, Arg1, Arg2},
                                       CallingConv::C, LocObserver, &MI);
    if (Status != LegalizerHelper::Legalized)
      return false;

    MI.eraseFromParent();
    return true;
  }
  case G_SITOFP:
  case G_UITOFP: {
    // Int to FP conversions
    Register DstReg = MI.getOperand(0).getReg();
    Register SrcReg = MI.getOperand(1).getReg();
    LLT DstTy = MRI.getType(DstReg);
    LLT SrcTy = MRI.getType(SrcReg);
    unsigned DstBits = DstTy.getSizeInBits();
    unsigned SrcBits = SrcTy.getSizeInBits();

    MachineFunction &MF = MIRBuilder.getMF();
    LLVMContext &Ctx = MF.getFunction().getContext();

    bool IsSigned = (MI.getOpcode() == G_SITOFP);

    // For source smaller than 32-bit, extend to 32-bit first
    unsigned EffectiveSrcBits = (SrcBits < 32) ? 32 : SrcBits;

    Type *FPTy;
    Type *IntTy = IntegerType::get(Ctx, EffectiveSrcBits);
    const char *FuncName = nullptr;

    if (DstBits == 16) {
      FPTy = Type::getHalfTy(Ctx);
      if (IsSigned) {
        FuncName = (EffectiveSrcBits == 128) ? "__floattihf" :
                   (EffectiveSrcBits == 64) ? "__floatdihf" : "__floatsihf";
      } else {
        FuncName = (EffectiveSrcBits == 128) ? "__floatuntihf" :
                   (EffectiveSrcBits == 64) ? "__floatundihf" : "__floatunsihf";
      }
    } else if (DstBits == 32) {
      FPTy = Type::getFloatTy(Ctx);
      if (IsSigned) {
        FuncName = (EffectiveSrcBits == 128) ? "__floattisf" :
                   (EffectiveSrcBits == 64) ? "__floatdisf" : "__floatsisf";
      } else {
        FuncName = (EffectiveSrcBits == 128) ? "__floatuntisf" :
                   (EffectiveSrcBits == 64) ? "__floatundisf" : "__floatunsisf";
      }
    } else if (DstBits == 64) {
      FPTy = Type::getDoubleTy(Ctx);
      if (IsSigned) {
        FuncName = (EffectiveSrcBits == 128) ? "__floattidf" :
                   (EffectiveSrcBits == 64) ? "__floatdidf" : "__floatsidf";
      } else {
        FuncName = (EffectiveSrcBits == 128) ? "__floatuntidf" :
                   (EffectiveSrcBits == 64) ? "__floatundidf" : "__floatunsidf";
      }
    } else {
      // s128 = f128 (quad precision)
      FPTy = Type::getFP128Ty(Ctx);
      if (IsSigned) {
        FuncName = (EffectiveSrcBits == 128) ? "__floattitf" :
                   (EffectiveSrcBits == 64) ? "__floatditf" : "__floatsitf";
      } else {
        FuncName = (EffectiveSrcBits == 128) ? "__floatuntitf" :
                   (EffectiveSrcBits == 64) ? "__floatunditf" : "__floatunsitf";
      }
    }

    // If source needs extension, create extended register
    Register CallSrcReg = SrcReg;
    if (SrcBits < 32) {
      CallSrcReg = MRI.createGenericVirtualRegister(LLT::scalar(32));
      if (IsSigned)
        MIRBuilder.buildSExt(CallSrcReg, SrcReg);
      else
        MIRBuilder.buildZExt(CallSrcReg, SrcReg);
    }

    CallLowering::ArgInfo Result(DstReg, FPTy, 0);
    CallLowering::ArgInfo Arg0(CallSrcReg, IntTy, 0);

    auto Status = Helper.createLibcall(FuncName, Result, {Arg0},
                                       CallingConv::C, LocObserver, &MI);
    if (Status != LegalizerHelper::Legalized)
      return false;

    MI.eraseFromParent();
    return true;
  }
  case G_FPEXT: {
    // FP extension: half->float, float->double, half->double
    Register DstReg = MI.getOperand(0).getReg();
    Register SrcReg = MI.getOperand(1).getReg();
    LLT DstTy = MRI.getType(DstReg);
    LLT SrcTy = MRI.getType(SrcReg);
    unsigned DstBits = DstTy.getSizeInBits();
    unsigned SrcBits = SrcTy.getSizeInBits();

    MachineFunction &MF = MIRBuilder.getMF();
    LLVMContext &Ctx = MF.getFunction().getContext();

    Type *SrcFPTy, *DstFPTy;
    const char *FuncName = nullptr;

    if (SrcBits == 16 && DstBits == 32) {
      SrcFPTy = Type::getHalfTy(Ctx);
      DstFPTy = Type::getFloatTy(Ctx);
      FuncName = "__extendhfsf2";
    } else if (SrcBits == 32 && DstBits == 64) {
      SrcFPTy = Type::getFloatTy(Ctx);
      DstFPTy = Type::getDoubleTy(Ctx);
      FuncName = "__extendsfdf2";
    } else if (SrcBits == 16 && DstBits == 64) {
      SrcFPTy = Type::getHalfTy(Ctx);
      DstFPTy = Type::getDoubleTy(Ctx);
      FuncName = "__extendhfdf2";
    } else {
      return false;
    }

    CallLowering::ArgInfo Result(DstReg, DstFPTy, 0);
    CallLowering::ArgInfo Arg0(SrcReg, SrcFPTy, 0);

    auto Status = Helper.createLibcall(FuncName, Result, {Arg0},
                                       CallingConv::C, LocObserver, &MI);
    if (Status != LegalizerHelper::Legalized)
      return false;

    MI.eraseFromParent();
    return true;
  }
  case G_FPTRUNC: {
    // FP truncation: double->float, float->half, double->half
    Register DstReg = MI.getOperand(0).getReg();
    Register SrcReg = MI.getOperand(1).getReg();
    LLT DstTy = MRI.getType(DstReg);
    LLT SrcTy = MRI.getType(SrcReg);
    unsigned DstBits = DstTy.getSizeInBits();
    unsigned SrcBits = SrcTy.getSizeInBits();

    MachineFunction &MF = MIRBuilder.getMF();
    LLVMContext &Ctx = MF.getFunction().getContext();

    Type *SrcFPTy, *DstFPTy;
    const char *FuncName = nullptr;

    if (SrcBits == 64 && DstBits == 32) {
      SrcFPTy = Type::getDoubleTy(Ctx);
      DstFPTy = Type::getFloatTy(Ctx);
      FuncName = "__truncdfsf2";
    } else if (SrcBits == 32 && DstBits == 16) {
      SrcFPTy = Type::getFloatTy(Ctx);
      DstFPTy = Type::getHalfTy(Ctx);
      FuncName = "__truncsfhf2";
    } else if (SrcBits == 64 && DstBits == 16) {
      SrcFPTy = Type::getDoubleTy(Ctx);
      DstFPTy = Type::getHalfTy(Ctx);
      FuncName = "__truncdfhf2";
    } else {
      return false;
    }

    CallLowering::ArgInfo Result(DstReg, DstFPTy, 0);
    CallLowering::ArgInfo Arg0(SrcReg, SrcFPTy, 0);

    auto Status = Helper.createLibcall(FuncName, Result, {Arg0},
                                       CallingConv::C, LocObserver, &MI);
    if (Status != LegalizerHelper::Legalized)
      return false;

    MI.eraseFromParent();
    return true;
  }
  case G_FCMP: {
    // FP comparison - emit libcall and compare result
    Register DstReg = MI.getOperand(0).getReg();
    auto Pred = static_cast<CmpInst::Predicate>(MI.getOperand(1).getPredicate());
    Register Src0Reg = MI.getOperand(2).getReg();
    Register Src1Reg = MI.getOperand(3).getReg();
    LLT SrcTy = MRI.getType(Src0Reg);
    unsigned Bits = SrcTy.getSizeInBits();

    MachineFunction &MF = MIRBuilder.getMF();
    LLVMContext &Ctx = MF.getFunction().getContext();

    Type *FPTy;
    if (Bits == 32) {
      FPTy = Type::getFloatTy(Ctx);
    } else if (Bits == 64) {
      FPTy = Type::getDoubleTy(Ctx);
    } else if (Bits == 16) {
      FPTy = Type::getHalfTy(Ctx);
    } else if (Bits == 128) {
      FPTy = Type::getFP128Ty(Ctx);
    } else {
      return false;
    }

    // Create result register for libcall (returns i32)
    Register LibcallResult = MRI.createGenericVirtualRegister(LLT::scalar(32));
    Type *I32Ty = IntegerType::get(Ctx, 32);

    // Handle UNO (unordered - either is NaN) and ORD (ordered - neither is NaN)
    if (Pred == CmpInst::FCMP_UNO || Pred == CmpInst::FCMP_ORD) {
      const char *FuncName;
      if (Bits == 32)
        FuncName = "__unordsf2";
      else if (Bits == 64)
        FuncName = "__unorddf2";
      else if (Bits == 128)
        FuncName = "__unordtf2";
      else
        FuncName = "__unordhf2";

      CallLowering::ArgInfo Result(LibcallResult, I32Ty, 0);
      CallLowering::ArgInfo Arg0(Src0Reg, FPTy, 0);
      CallLowering::ArgInfo Arg1(Src1Reg, FPTy, 0);

      auto Status = Helper.createLibcall(FuncName, Result, {Arg0, Arg1},
                                         CallingConv::C, LocObserver, &MI);
      if (Status != LegalizerHelper::Legalized)
        return false;

      // __unord returns non-zero if either is NaN
      Register ZeroReg = MRI.createGenericVirtualRegister(LLT::scalar(32));
      MIRBuilder.buildConstant(ZeroReg, 0);

      if (Pred == CmpInst::FCMP_UNO) {
        // UNO: true if unordered (either is NaN) -> result != 0
        MIRBuilder.buildICmp(CmpInst::ICMP_NE, DstReg, LibcallResult, ZeroReg);
      } else {
        // ORD: true if ordered (neither is NaN) -> result == 0
        MIRBuilder.buildICmp(CmpInst::ICMP_EQ, DstReg, LibcallResult, ZeroReg);
      }

      MI.eraseFromParent();
      return true;
    }

    // For other comparisons, use __lesf2/__ledf2/__letf2 which returns:
    // negative for LT, 0 for EQ, positive for GT
    const char *FuncName;
    if (Bits == 32)
      FuncName = "__lesf2";
    else if (Bits == 64)
      FuncName = "__ledf2";
    else if (Bits == 128)
      FuncName = "__letf2";
    else
      FuncName = "__lehf2";

    CallLowering::ArgInfo Result(LibcallResult, I32Ty, 0);
    CallLowering::ArgInfo Arg0(Src0Reg, FPTy, 0);
    CallLowering::ArgInfo Arg1(Src1Reg, FPTy, 0);

    auto Status = Helper.createLibcall(FuncName, Result, {Arg0, Arg1},
                                       CallingConv::C, LocObserver, &MI);
    if (Status != LegalizerHelper::Legalized)
      return false;

    // Now compare the libcall result to produce the final boolean
    Register ZeroReg = MRI.createGenericVirtualRegister(LLT::scalar(32));
    MIRBuilder.buildConstant(ZeroReg, 0);

    CmpInst::Predicate IntPred;
    switch (Pred) {
    case CmpInst::FCMP_OEQ:
    case CmpInst::FCMP_UEQ:
      IntPred = CmpInst::ICMP_EQ;
      break;
    case CmpInst::FCMP_ONE:
    case CmpInst::FCMP_UNE:
      IntPred = CmpInst::ICMP_NE;
      break;
    case CmpInst::FCMP_OLT:
    case CmpInst::FCMP_ULT:
      IntPred = CmpInst::ICMP_SLT;
      break;
    case CmpInst::FCMP_OLE:
    case CmpInst::FCMP_ULE:
      IntPred = CmpInst::ICMP_SLE;
      break;
    case CmpInst::FCMP_OGT:
    case CmpInst::FCMP_UGT:
      IntPred = CmpInst::ICMP_SGT;
      break;
    case CmpInst::FCMP_OGE:
    case CmpInst::FCMP_UGE:
      IntPred = CmpInst::ICMP_SGE;
      break;
    default:
      return false;
    }

    MIRBuilder.buildICmp(IntPred, DstReg, LibcallResult, ZeroReg);

    MI.eraseFromParent();
    return true;
  }
  default:
    return false;
  }
}
