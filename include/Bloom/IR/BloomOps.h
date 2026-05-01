#ifndef BLOOM_IR_BLOOMOPS_H
#define BLOOM_IR_BLOOMOPS_H

#include "mlir/IR/OpDefinition.h"
#include "mlir/IR/OpImplementation.h"
#include "mlir/Interfaces/SideEffectInterfaces.h"

#include "Bloom/IR/BloomDialect.h"
#include "Bloom/IR/BloomTypes.h"

#define GET_OP_CLASSES
#include "Bloom/IR/BloomOps.h.inc"

#endif // BLOOM_IR_BLOOMOPS_H
