#ifndef BLOOM_MLIRGEN_H
#define BLOOM_MLIRGEN_H

#include <memory>
#include <tao/pegtl/contrib/parse_tree.hpp>

namespace mlir {
class MLIRContext;
template <typename OpTy> class OwningOpRef;
class ModuleOp;
}

namespace bloom::gen {

mlir::OwningOpRef<mlir::ModuleOp> module(
    mlir::MLIRContext &context,
    const tao::pegtl::parse_tree::node &root);

}

#endif // BLOOM_MLIRGEN_H
