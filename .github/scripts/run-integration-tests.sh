#!/usr/bin/env bash
# Run the CDT integration tests, after checking that every required WASM runtime has tests registered.
#
# Usage: run-integration-tests.sh <cdt-build-dir> <jobs> <runtime>...
#
# tests/integration/CMakeLists.txt registers each suite once per runtime the wire-sysio build enables and labels
# the entry with that runtime. Each runtime named here must have at least one entry, so a wire-sysio build that
# no longer enables one fails the run instead of quietly testing less.
set -euo pipefail

die() {
   echo "::error::$*" >&2
   exit 1
}

[[ $# -ge 3 ]] || die "usage: run-integration-tests.sh <cdt-build-dir> <jobs> <runtime>..."
test_dir="$1/tests/integration"
jobs="$2"
shift 2

[[ -f "$test_dir/CTestTestfile.cmake" ]] \
   || die "no integration tests in $test_dir; configure CDT with -DENABLE_INTEGRATION_TESTS=ON"

for runtime in "$@"; do
   # The label regex is anchored: an unanchored sys-vm would also match sys-vm-jit and sys-vm-oc.
   count="$(ctest --test-dir "$test_dir" -N -L "^${runtime}\$" \
      | sed -nE 's/^Total Tests:[[:space:]]*([0-9]+).*/\1/p' | tail -n 1)"
   if [[ -z "$count" || "$count" -eq 0 ]]; then
      die "no integration tests are registered for runtime ${runtime}"
   fi
   echo "${runtime}: ${count} integration tests"
done

ctest --test-dir "$test_dir" -j "$jobs" --output-on-failure
