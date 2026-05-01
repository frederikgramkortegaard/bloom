include "mlir/IR/OpBase.td"

def Bloom_Dialect : Dialect {
  let name = "bloom";
  let cppNamespace = "::mlir::bloom";
  let summary = "Bloom language dialect";

  let useDefaultAttributePrinterParser = 1;
  let useDefaultTypePrinterParser = 1;
}
