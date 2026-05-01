#ifndef BLOOM_IR_BLOOMTYPES_H
#define BLOOM_IR_BLOOMTYPES_H

#include "mlir/IR/Types.h"
#include "mlir/IR/BuiltinAttributes.h"

#define GET_ATTRDEF_CLASSES
#include "Bloom/IR/BloomAttrs.h.inc"

#define GET_TYPEDEF_CLASSES
#include "Bloom/IR/BloomTypes.h.inc"

#endif // BLOOM_IR_BLOOMTYPES_H
