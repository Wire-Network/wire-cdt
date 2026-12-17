#!/bin/bash
# The native tester's print_fmt specializes fmt's two functions that divide a 128-bit integer
# (libraries/native/print_fmt.cpp): the division would call __udivti3, and librt defines that name with the wasm calling
# convention. Fails if the tester's print_fmt object refers to __udivti3, __umodti3, __divti3 or __modti3.
#
# Usage: native_print_division_tests.sh <build_dir>
set -euo pipefail

BUILD_DIR="$(cd "$1" && pwd)"
LIB="${BUILD_DIR}/lib/libnative.a"
NM="${BUILD_DIR}/bin/llvm-nm"
MEMBER="print_fmt.cpp.obj"

WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT
(cd "${WORK}" && ar x "${LIB}" "${MEMBER}")

# The object must be the tester's print_fmt, so an empty or renamed member cannot pass.
DEFINED="$("${NM}" --defined-only "${WORK}/${MEMBER}")"
if ! grep -q 'format_print_fmt' <<< "${DEFINED}"; then
   echo "FAIL: ${MEMBER} in ${LIB} does not define sysio::cdt::format_print_fmt"
   exit 1
fi

DIVISIONS="$("${NM}" --undefined-only "${WORK}/${MEMBER}" | awk '{print $NF}' | grep -E '^_?__(u?div|u?mod)ti3$' || true)"
if [[ -n "${DIVISIONS}" ]]; then
   echo "FAIL: ${MEMBER} refers to 128-bit division helpers:"
   echo "${DIVISIONS}"
   exit 1
fi
echo "PASS: ${MEMBER} makes no 128-bit division call"
