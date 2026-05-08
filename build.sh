#!/bin/bash
set -e

LLVM_PREFIX=$(brew --prefix llvm)
MLIR_DIR="$LLVM_PREFIX/lib/cmake/mlir"
LLVM_DIR="$LLVM_PREFIX/lib/cmake/llvm"

case "${1:-build}" in
  configure)
    cmake -B build -DMLIR_DIR="$MLIR_DIR" -DLLVM_DIR="$LLVM_DIR"
    ;;
  build)
    cmake -B build -DMLIR_DIR="$MLIR_DIR" -DLLVM_DIR="$LLVM_DIR"
    cmake --build build
    ;;
  clean)
    rm -rf build
    ;;
  test)
    ctest --test-dir build --output-on-failure
    ;;
  run)
    ./build/bloom "$2"
    ;;
  *)
    echo "Usage: ./build.sh [configure|build|clean|test|run <file>]"
    ;;
esac
