#!/bin/bash
# Pins the pre-launch host interface on the CDT side: no CDT-built contract imports one of the 22 host functions the
# chain removed, a contract that prints imports print_fmt and nothing else for console output, and cdt.imports lists the
# chain's host functions.
#
# The removed names keep two lives inside the CDT, both of which this guards:
#   - cdt.imports (the link allow-list for undeclared calls) must no longer list them;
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

# Every host function of the chain: wire-sysio's genesis intrinsics.
readonly HOST_FUNCTIONS=(action_data_size alt_bn128_add alt_bn128_mul alt_bn128_pair assert_recover_key
                         assert_ripemd160 assert_sha1 assert_sha256 assert_sha512 blake2_f blake2b_256 bls_fp_exp
                         bls_fp_mod bls_fp_mul bls_g1_add bls_g1_map bls_g1_weighted_sum bls_g2_add bls_g2_map
                         bls_g2_weighted_sum bls_pairing check_permission_authorization
                         check_transaction_authorization current_receiver current_time ed25519_verify get_action
                         get_active_producers get_block_num get_code_hash get_parameters_packed
                         get_permission_lower_bound get_ram_usage get_resource_limits get_sender
                         get_wasm_parameters_packed has_auth is_account is_feature_activated is_privileged
                         k1_recover kv_erase kv_get kv_idx_create kv_idx_destroy kv_idx_erase kv_idx_find
                         kv_idx_lower_bound kv_idx_next kv_idx_prev kv_idx_read kv_idx_store kv_idx_update
                         kv_it_create kv_it_destroy kv_it_lower_bound kv_it_next kv_it_prev kv_it_read kv_set memcpy
                         memmove memset mod_exp preactivate_feature print_fmt read_action_data read_transaction
                         recover_key require_auth require_auth2 require_recipient ripemd160 send_inline
                         set_action_return_value set_finalizers set_parameters_packed set_privileged
                         set_proposed_producers set_resource_limits set_wasm_parameters_packed sha1 sha256 sha3
                         sha512 sysio_assert_code sysio_assert_message sysio_exit)

# Prints a wasm module's env import names, one per line. Fails if the module cannot be read.
imports_of() {
    "${BIN}/sysio-wasm2wast" "$1" 2>/dev/null | sed -n 's/.*(import "env" "\([^"]*\)".*/\1/p'
}

# Fails `desc` if module `wasm` cannot be read or imports a removed name. Leaves its import names in IMPORTS.
check_module() {
    local desc="$1" wasm="$2"
    if IMPORTS="$(imports_of "$wasm")"; then
        check_no_removed "$desc" <<< "$IMPORTS"
    else
        fail "$desc (cannot read ${wasm})"
    fi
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
# The names cdt.imports lists: the first word of each entry, comment lines skipped.
IMPORT_NAMES="$(sed '/^[[:space:]]*#/d' "${BUILD_DIR}/cdt.imports" | awk 'NF { print $1 }' | sort)"
check_no_removed "cdt.imports lists none of the removed host functions" <<< "$IMPORT_NAMES"
if [ "$IMPORT_NAMES" = "$(printf '%s\n' "${HOST_FUNCTIONS[@]}" | sort)" ]; then
    pass "cdt.imports lists exactly the chain's ${#HOST_FUNCTIONS[@]} host functions"
else
    fail "cdt.imports lists exactly the chain's host functions"
    diff <(printf '%s\n' "${HOST_FUNCTIONS[@]}" | sort) <(echo "$IMPORT_NAMES") | sed 's/^/      /' || true
fi

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

# --- calls declared without the CDT's import attribute link only through the allow-list ---
cat > "${WORK}/plain.c" <<'EOF'
#include <stdint.h>
uint32_t get_parameters_packed( const char* ids, uint32_t ids_len, char* params, uint32_t params_len );
void     set_parameters_packed( const char* params, uint32_t params_len );

void apply( uint64_t receiver, uint64_t code, uint64_t action ) {
   char buffer[64];
   set_parameters_packed( buffer, get_parameters_packed( buffer, 1, buffer + 1, sizeof(buffer) - 1 ) );
}
EOF
if ( cd "$WORK" && "${BIN}/cdt-cc" plain.c -o plain.wasm > plain.log 2>&1 ); then
    PLAIN_IMPORTS="$(imports_of "${WORK}/plain.wasm")"
    if grep -qx "get_parameters_packed" <<< "$PLAIN_IMPORTS" && grep -qx "set_parameters_packed" <<< "$PLAIN_IMPORTS"; then
        pass "plain declarations of the parameter calls link as imports"
    else
        fail "plain declarations of the parameter calls link as imports (imports: $(echo $PLAIN_IMPORTS))"
    fi
else
    fail "plain declarations of the parameter calls link as imports"
    sed 's/^/      /' "${WORK}/plain.log"
fi

# --- a contract that prints every way the CDT can ---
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
    check_module "it imports none of the removed host functions" "${WORK}/printer.wasm"
    if grep -qx "print_fmt" <<< "$IMPORTS"; then pass "it imports print_fmt"; else fail "it imports print_fmt"; fi
    UNEXPECTED="$(grep -v -x -e print_fmt -e sysio_assert_message -e sysio_assert_code -e memcpy -e memmove \
                         -e memset -e action_data_size -e read_action_data <<< "$IMPORTS" || true)"
    if [ -z "$UNEXPECTED" ]; then
        pass "its only console import is print_fmt"
    else
        fail "its only console import is print_fmt (also imports: $(echo $UNEXPECTED))"
    fi
else
    fail "a contract using print_fmt, print, printf, puts, abort and a pure virtual call links"
    sed 's/^/      /' "${WORK}/build.log"
fi

# --- a module that cannot be read fails the scan instead of looking like one without imports ---
printf 'not a module' > "${WORK}/unreadable.wasm"
if ( FAIL=0; check_module "unreadable" "${WORK}/unreadable.wasm" > /dev/null; [ "$FAIL" -eq 1 ] ); then
    pass "an unreadable module fails the scan"
else
    fail "an unreadable module fails the scan"
fi

# --- every test contract the CDT builds ---
scanned=0
while IFS= read -r wasm; do
    scanned=$((scanned + 1))
    check_module "$(basename "$wasm") imports none of the removed host functions" "$wasm"
done < <(find "$CONTRACTS_DIR" -name '*.wasm' -type f | sort)
if [ "$scanned" -gt 0 ]; then pass "scanned ${scanned} test contracts"; else fail "found test contracts to scan"; fi

echo "Results: ${PASS} passed, ${FAIL} failed"
[ "$FAIL" -eq 0 ]
