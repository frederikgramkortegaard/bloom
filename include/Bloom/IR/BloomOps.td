include "mlir/IR/OpBase.td"
include "mlir/Interfaces/SideEffectInterfaces.td"
include "Bloom/IR/BloomTypes.td"

class Bloom_Op<string mnemonic, list<Trait> traits = []> :
    Op<Bloom_Dialect, mnemonic, traits>;

