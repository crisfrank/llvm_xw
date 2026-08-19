add_llvm_component_group(XIA)

set(LLVM_TARGET_DEFINITIONS XIA.td)

tablegen(LLVM XIAGenAsmWriter.inc -gen-asm-writer)
tablegen(LLVM XIAGenDAGISel.inc -gen-dag-isel)
tablegen(LLVM XIAGenInstrInfo.inc -gen-instr-info)
tablegen(LLVM XIAGenRegisterInfo.inc -gen-register-info)
tablegen(LLVM XIAGenSDNodeInfo.inc -gen-sd-node-info)
tablegen(LLVM XIAGenSubtargetInfo.inc -gen-subtarget)

add_public_tablegen_target(XIACommonTableGen)

add_llvm_target(XIACodeGen
  XIAAsmPrinter.cpp
  XIAFrameLowering.cpp
  XIAInstrInfo.cpp
  XIAISelDAGToDAG.cpp
  XIAISelLowering.cpp
  XIARegisterInfo.cpp
  XIASelectionDAGInfo.cpp
  XIASubtarget.cpp
  XIATargetMachine.cpp

  LINK_COMPONENTS
  AsmPrinter
  CodeGen
  CodeGenTypes
  Core
  MC
  SelectionDAG
  Support
  Target
  TargetParser
  XIADesc
  XIAInfo

  ADD_TO_COMPONENT
  XIA
  )

add_subdirectory(MCTargetDesc)
add_subdirectory(TargetInfo)
