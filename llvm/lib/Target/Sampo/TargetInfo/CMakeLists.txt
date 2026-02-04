add_llvm_component_library(LLVMSampoInfo
  SampoTargetInfo.cpp

  LINK_COMPONENTS
  MC
  Support

  ADD_TO_COMPONENT
  Sampo
)
