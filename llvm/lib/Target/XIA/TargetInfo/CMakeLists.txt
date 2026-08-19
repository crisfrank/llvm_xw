add_llvm_component_library(LLVMXIAInfo
  XIATargetInfo.cpp

  LINK_COMPONENTS
  MC
  Support

  ADD_TO_COMPONENT
  XIA
  )
