add_llvm_component_library(LLVMSampoDesc
  SampoAsmBackend.cpp
  SampoELFObjectWriter.cpp
  SampoInstPrinter.cpp
  SampoMCAsmInfo.cpp
  SampoMCCodeEmitter.cpp
  SampoMCTargetDesc.cpp

  LINK_COMPONENTS
  MC
  SampoInfo
  Support

  ADD_TO_COMPONENT
  Sampo
)
