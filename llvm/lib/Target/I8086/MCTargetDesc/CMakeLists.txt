add_llvm_component_library(LLVMI8086Desc
  I8086MCTargetDesc.cpp
  I8086Codec.cpp
  I8086AsmBackend.cpp

  LINK_COMPONENTS
  MC
  I8086Info
  Support

  ADD_TO_COMPONENT
  I8086
  )
