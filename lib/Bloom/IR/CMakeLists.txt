add_mlir_dialect_library(BloomIR
  BloomDialect.cpp

  DEPENDS
  BloomOpsIncGen

  LINK_LIBS PUBLIC
  MLIRIR
  MLIRSupport
)
