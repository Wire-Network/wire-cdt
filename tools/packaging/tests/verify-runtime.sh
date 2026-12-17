#!/bin/sh
# Verify the extracted toolchain from outside its default installation prefix.
set -eu
cdt=$(cd "$1" && pwd -P)
unset LD_LIBRARY_PATH LD_PRELOAD DYLD_LIBRARY_PATH DYLD_FALLBACK_LIBRARY_PATH DYLD_INSERT_LIBRARIES
fail() { echo "Runtime smoke failed: $1" >&2; exit 1; }

for tool in clang wasm-ld llvm-objdump; do
    "$cdt/bin/$tool" --version >/dev/null
done
resources=$("$cdt/bin/clang" -print-resource-dir)
[ "$resources" = "$cdt/lib/clang/23" ] && [ -f "$resources/include/stddef.h" ] \
    || fail "Clang resource directory escaped CDT: $resources"

if [ "$(uname -s)" = "Darwin" ]; then
    linkage=$(otool -L "$cdt"/bin/clang "$cdt"/bin/wasm-ld "$cdt"/bin/cdt-cpp "$cdt"/lib/llvm/*.dylib)
    if printf '%s\n' "$linkage" | grep -Eq '^[[:space:]]+/(opt/homebrew|usr/local)/'; then
        fail "runtime depends on a Homebrew path"
    fi
else
    linkage=$(ldd "$cdt/bin/clang")
    printf '%s\n' "$linkage" | grep -F "=> $cdt/bin/../lib/llvm/libLLVM.so." >/dev/null \
        || fail "Clang did not load the bundled LLVM library"
fi

smoke=$(mktemp -d)
trap 'rm -rf "$smoke"' EXIT
cd "$smoke"
cat > hello.cpp <<'EOF'
#include <sysio/sysio.hpp>
struct [[sysio::contract]] hello : sysio::contract {
   using sysio::contract::contract;
   [[sysio::action]] void hi() {}
};
EOF
cat > CMakeLists.txt <<'EOF'
cmake_minimum_required(VERSION 3.19)
project(cdt_packaging_smoke CXX)
find_package(cdt CONFIG REQUIRED)
add_library(hello STATIC hello.cpp)
target_include_directories(hello PRIVATE "${CDT_ROOT}/include/sysiolib/contracts")
EOF
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="$cdt/lib/cmake/cdt/CDTWasmToolchain.cmake"
cmake --build build
test -s build/libhello.a
"$cdt/bin/cdt-cpp" -abigen -contract hello -o hello.wasm hello.cpp
test -s hello.wasm
test -s hello.abi
