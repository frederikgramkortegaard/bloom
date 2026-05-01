#include "Bloom/IR/BloomDialect.h"
#include "Bloom/IR/BloomOps.h"
#include "Bloom/IR/BloomTypes.h"

#include "mlir/IR/Builders.h"
#include "mlir/IR/DialectImplementation.h"
#include "llvm/ADT/TypeSwitch.h"

#include "Bloom/IR/BloomDialect.cpp.inc"

#define GET_ATTRDEF_CLASSES
#include "Bloom/IR/BloomAttrs.cpp.inc"

#define GET_TYPEDEF_CLASSES
#include "Bloom/IR/BloomTypes.cpp.inc"

#define GET_OP_CLASSES
#include "Bloom/IR/BloomOps.cpp.inc"

void mlir::bloom::BloomDialect::initialize() {
  addAttributes<
#define GET_ATTRDEF_LIST
#include "Bloom/IR/BloomAttrs.cpp.inc"
  >();

  addTypes<
#define GET_TYPEDEF_LIST
#include "Bloom/IR/BloomTypes.cpp.inc"
  >();

  addOperations<
#define GET_OP_LIST
#include "Bloom/IR/BloomOps.cpp.inc"
  >();
}
