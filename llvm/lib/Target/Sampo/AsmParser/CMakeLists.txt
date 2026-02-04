add_llvm_component_library(LLVMSampoAsmParser
  SampoAsmParser.cpp

  LINK_COMPONENTS
  MC
  MCParser
  SampoDesc
  SampoInfo
  Support

  ADD_TO_COMPONENT
  Sampo
)
