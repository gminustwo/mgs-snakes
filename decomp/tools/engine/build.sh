#!/bin/sh
# Builds the test engine: run from the repo root.
mkdir -p build
case $(uname -s) in
Darwin) ${CLANGXX:-clang++} -O2 -ffp-contract=off -std=c++20 -dynamiclib tools/engine/engine.cpp -o build/engine.so ;;
Linux) ${CLANGXX:-clang++} -O2 -march=x86-64-v3 -ffp-contract=off -std=c++20 -shared -fPIC tools/engine/engine.cpp -o build/engine.so ;;
*) ${CLANGXX:-/c/msys64/ucrt64/bin/clang++} -O2 -march=x86-64-v3 -ffp-contract=off -std=c++20 -shared -static tools/engine/engine.cpp -o build/engine.dll ;;
esac
