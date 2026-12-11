#!/bin/bash
# Pins the pre-launch host interface on the CDT side: no CDT-built contract imports one of the 22 host functions the
# chain removed, and a contract that prints imports print_fmt and nothing else for console output.
#
# The removed names keep two lives inside the CDT, both of which this guards:
#   - cdt.imports (the link allow-list for undeclared calls) must no longer list them, and must list print_fmt;
#   - libc and libc++ code compiled into a contract (printf, abort, the pure-virtual handler) still calls the old
#     names prints_l, abort and sysio_assert, which sysiolib now defines, so they resolve inside the contract.
# A contract exercising all of those is built and its imports checked; then every test contract the CDTWasmTests
# sub-build produced is scanned.
#
# Usage: host_imports_tests.sh <build_dir>
set -euo pipefail

BUILD_DIR="$(cd "$1" && pwd)"
BIN="${BUILD_DIR}/bin"
CONTRACTS_DIR="${BUILD_DIR}/tests/unit/test_contracts"
PASS=0
FAIL=0

pass() { echo "  PASS: $1"; PASS=$((PASS + 1)); }
fail() { echo "  FAIL: $1"; FAIL=$((FAIL + 1)); }

readonly REMOVED=(publication_time transaction_size expiration tapos_block_num tapos_block_prefix
                  set_proposed_producers_ex get_blockchain_parameters_packed set_blockchain_parameters_packed memcmp
                  sysio_assert abort prints prints_l printi printui printi128 printui128 printsf printdf printqf
                  printn printhex)

# Prints a wasm module's env import names, one per line.
imports_of() {
    "${BIN}/sysio-wasm2wast" "$1" 2>/dev/null | sed -n 's/.*(import "env" "\([^"]*\)".*/\1/p'
}

# Fails `desc` if any removed name is among the import names on stdin.
check_no_removed() {
    local desc="$1" found="" name list
    list="$(cat)"
    for name in "${REMOVED[@]}"; do
        if grep -qx "$name" <<< "$list"; then found+=" $name"; fi
    done
    if [ -z "$found" ]; then pass "$desc"; else fail "$desc (imports:${found})"; fi
}

echo "=== Host Import Tests ==="

# --- the allow-list ---
IMPORTS_FILE="${BUILD_DIR}/cdt.imports"
check_no_removed "cdt.imports lists none of the removed host functions" < "$IMPORTS_FILE"
if grep -qx "print_fmt" "$IMPORTS_FILE"; then pass "cdt.imports lists print_fmt"; else fail "cdt.imports lists print_fmt"; fi

# --- a contract that prints every way the CDT can ---
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
cat > "${WORK}/printer.cpp" <<'EOF'
#include <sysio/sysio.hpp>
#include <sysio/asset.hpp>
#include <cstdio>
#include <cstdlib>

struct base { virtual void f() = 0; virtual ~base() {} };
struct derived : base { void f() override { sysio::print( "derived" ); } };

class [[sysio::contract("printer")]] printer : public sysio::contract {
 public:
   using contract::contract;

   [[sysio::action]] void run( uint64_t a, std::string s, sysio::asset q ) {
      sysio::print_fmt( "{} {:>12} {:#x} {:.3f} {} {}\n", a, sysio::name{ a }, 255u, 3.14, q, sysio::checksum256() );
      sysio::print( "s=", s, ' ', a );
      sysio::printhex( s.data(), s.size() );
      q.print();
      printf( "printf %d\n", static_cast<int>( a ) );
      puts( "puts" );
      base* b = new derived;
      b->f();
      delete b;
      if ( a == 7 )
         abort();
      sysio::check( a != 9, "nine" );
   }
};
EOF
if ( cd "$WORK" && "${BIN}/cdt-cpp" -contract printer -abigen printer.cpp -o printer.wasm > build.log 2>&1 ); then
    pass "a contract using print_fmt, print, printf, puts, abort and a pure virtual call links"
    PRINTER_IMPORTS="$(imports_of "${WORK}/printer.wasm")"
    check_no_removed "it imports none of the removed host functions" <<< "$PRINTER_IMPORTS"
    if grep -qx "print_fmt" <<< "$PRINTER_IMPORTS"; then pass "it imports print_fmt"; else fail "it imports print_fmt"; fi
    UNEXPECTED="$(grep -v -x -e print_fmt -e sysio_assert_message -e sysio_assert_code -e memcpy -e memmove \
                         -e memset -e action_data_size -e read_action_data <<< "$PRINTER_IMPORTS" || true)"
    if [ -z "$UNEXPECTED" ]; then
        pass "its only console import is print_fmt"
    else
        fail "its only console import is print_fmt (also imports: $(echo $UNEXPECTED))"
    fi
else
    fail "a contract using print_fmt, print, printf, puts, abort and a pure virtual call links"
    sed 's/^/      /' "${WORK}/build.log"
fi

# --- every test contract the CDT builds ---
scanned=0
while IFS= read -r wasm; do
    scanned=$((scanned + 1))
    check_no_removed "$(basename "$wasm") imports none of the removed host functions" < <(imports_of "$wasm")
done < <(find "$CONTRACTS_DIR" -name '*.wasm' -type f | sort)
if [ "$scanned" -gt 0 ]; then pass "scanned ${scanned} test contracts"; else fail "found test contracts to scan"; fi

echo "Results: ${PASS} passed, ${FAIL} failed"
[ "$FAIL" -eq 0 ]
