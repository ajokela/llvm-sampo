add_llvm_component_library(LLVMSampoDisassembler
  SampoDisassembler.cpp

  LINK_COMPONENTS
  MCDisassembler
  SampoDesc
  SampoInfo
  Support

  ADD_TO_COMPONENT
  Sampo
)
