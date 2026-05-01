include "mlir/IR/AttrTypeBase.td"
include "Bloom/IR/BloomDialect.td"

// Dimension: either a concrete int64 or a symbolic name
def Bloom_DimAttr : AttrDef<Bloom_Dialect, "Dim"> {
  let mnemonic = "dim";
  let summary = "A dimension that is either concrete (int) or symbolic (name)";

  let parameters = (ins
    OptionalParameter<"std::optional<int64_t>">:$value,
    OptionalParameter<"std::optional<StringRef>">:$symbol
  );

  // Custom printer/parser needed for this
  let hasCustomAssemblyFormat = 1;
}

// Tensor type with symbolic shape
def Bloom_TensorType : TypeDef<Bloom_Dialect, "Tensor"> {
  let mnemonic = "tensor";
  let summary = "Bloom tensor with symbolic shape";

  let parameters = (ins
    ArrayRefParameter<"mlir::bloom::DimAttr">:$shape,
    "Type":$elementType
  );

  let hasCustomAssemblyFormat = 1;
}
