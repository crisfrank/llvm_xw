add_llvm_component_library(LLVMXIADesc
  XIAInstPrinter.cpp
  XIAMCAsmInfo.cpp
  XIAMCTargetDesc.cpp

  LINK_COMPONENTS
  MC
  Support
  TargetParser
  XIAInfo

  ADD_TO_COMPONENT
  XIA
  )

add_dependencies(LLVMXIADesc XIACommonTableGen)
