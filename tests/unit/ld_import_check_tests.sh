#!/usr/bin/env bash
#
# cdt-ld checks the linked module's imports against the host function list: a link whose module imports a function
# the list does not name fails and leaves no module behind, and -imports=<file> selects the list, which is read the
# way wasm-ld reads --allow-undefined-file (surrounding whitespace trimmed, blank and '#' lines skipped). The
# build-fail toolchain test non_host_import covers the diagnostics against the toolchain's own cdt.imports.
#
# Usage: ld_import_check_tests.sh <cdt-bin-dir>
set -u

BIN="$(cd "${1:?usage: ld_import_check_tests.sh <cdt-bin-dir>}" && pwd)" || exit 1
CDT_CPP="$BIN/cdt-cpp"
[ -x "$CDT_CPP" ] || { echo "FAIL: missing tool $CDT_CPP"; exit 1; }

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
cd "$TMP"
fail=0

pass_case() { echo "ok[$1]"; }
fail_case() { echo "FAIL[$1]: $2"; [ -f "$1.log" ] && sed 's/^/      /' "$1.log"; fail=1; }

readonly NOT_HOST="imports env.declared_function, which is not a chain host function"

cat > declared.cpp <<'EOF'
#include <stdint.h>
extern "C" {
   __attribute__((sysio_wasm_import)) void declared_function(uint64_t);
   void apply(uint64_t receiver, uint64_t, uint64_t) { declared_function(receiver); }
}
EOF

# link <case> [cdt-cpp flags...]: links declared.cpp into <case>.wasm, output in <case>.log; returns cdt-cpp's status.
link() {
   local name="$1"
   shift
   "$CDT_CPP" declared.cpp -o "$name.wasm" "$@" > "$name.log" 2>&1
}

# expect_refused <case> [cdt-cpp flags...]: the link fails, names the import, and leaves no module, even over a
# module an earlier link left at the output path.
expect_refused() {
   local name="$1"
   shift
   echo "an earlier module" > "$name.wasm"
   if link "$name" "$@"; then
      fail_case "$name" "link succeeded"
   elif ! grep -qF "$NOT_HOST" "$name.log"; then
      fail_case "$name" "diagnostic does not name env.declared_function"
   elif [ -e "$name.wasm" ]; then
      fail_case "$name" "failed link left $name.wasm"
   else
      pass_case "$name"
   fi
}

# The toolchain's cdt.imports does not list declared_function.
expect_refused default_list

# A list naming declared_function, padded and among comment and blank lines, lets the module import it.
printf '# host functions of a test host\n\n   \n   declared_function\t \n' > host.imports
if ! link listed -imports="$TMP/host.imports"; then
   fail_case listed "link failed"
elif [ ! -s listed.wasm ]; then
   fail_case listed "link left no module"
else
   pass_case listed
fi

# A name on a comment line is not listed.
printf '# declared_function\n#declared_function\n' > commented.imports
expect_refused comment_line -imports="$TMP/commented.imports"

exit $fail
