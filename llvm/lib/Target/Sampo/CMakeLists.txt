add_llvm_component_group(Sampo)

set(LLVM_TARGET_DEFINITIONS Sampo.td)

tablegen(LLVM SampoGenAsmMatcher.inc -gen-asm-matcher)
tablegen(LLVM SampoGenAsmWriter.inc -gen-asm-writer)
tablegen(LLVM SampoGenCallingConv.inc -gen-callingconv)
tablegen(LLVM SampoGenDAGISel.inc -gen-dag-isel)
tablegen(LLVM SampoGenDisassemblerTables.inc -gen-disassembler)
tablegen(LLVM SampoGenGlobalISel.inc -gen-global-isel)
tablegen(LLVM SampoGenInstrInfo.inc -gen-instr-info)
tablegen(LLVM SampoGenMCCodeEmitter.inc -gen-emitter)
tablegen(LLVM SampoGenMCPseudoLowering.inc -gen-pseudo-lowering)
tablegen(LLVM SampoGenRegisterBank.inc -gen-register-bank)
tablegen(LLVM SampoGenRegisterInfo.inc -gen-register-info)
tablegen(LLVM SampoGenSubtargetInfo.inc -gen-subtarget)

add_public_tablegen_target(SampoCommonTableGen)

add_llvm_target(SampoCodeGen
  SampoAsmPrinter.cpp
  SampoCallLowering.cpp
  SampoFrameLowering.cpp
  SampoInstrInfo.cpp
  SampoInstructionSelector.cpp
  SampoISelLowering.cpp
  SampoLegalizerInfo.cpp
  SampoMCInstLower.cpp
  SampoRegisterBankInfo.cpp
  SampoRegisterInfo.cpp
  SampoSubtarget.cpp
  SampoTargetMachine.cpp

  DEPENDS
  intrinsics_gen

  LINK_COMPONENTS
  Analysis
  AsmPrinter
  BinaryFormat
  CodeGen
  CodeGenTypes
  Core
  GlobalISel
  MC
  SampoDesc
  SampoInfo
  SelectionDAG
  Support
  Target
  TargetParser
  TransformUtils

  ADD_TO_COMPONENT
  Sampo
)

add_subdirectory(AsmParser)
add_subdirectory(Disassembler)
add_subdirectory(MCTargetDesc)
add_subdirectory(TargetInfo)
