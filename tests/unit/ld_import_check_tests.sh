#!/usr/bin/env bash
#
# cdt-ld links a wasm module into a new file, checks its imports against the host function list there, and only then
# installs it at the requested output:
#   * a refused link creates no output and leaves an existing output unchanged, and the file it linked into is gone;
#   * an output that is not a regular file, such as a symlink to /dev/null, receives the module and stays in place;
#   * -imports=<file> selects the host function list, one `<name> [(param ...)] [(result ...)]` entry per line, with
#     surrounding whitespace trimmed and blank and '#' lines skipped; a malformed entry fails the link.
# The build-fail toolchain tests non_host_import and host_import_type cover the diagnostics against the toolchain's
# own cdt.imports.
#
# Usage: ld_import_check_tests.sh <cdt-bin-dir>
set -u

BIN="$(cd "${1:?usage: ld_import_check_tests.sh <cdt-bin-dir>}" && pwd)" || exit 1
CDT_CPP="$BIN/cdt-cpp"
[ -x "$CDT_CPP" ] || { echo "FAIL: missing tool $CDT_CPP"; exit 1; }

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
cd "$TMP"
# The temporary directory cdt-ld creates its files in, checked for leftovers after every link.
export TMPDIR="$TMP/tmpdir"
mkdir "$TMPDIR"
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

# link <case> <output> [cdt-cpp flags...]: links declared.cpp into <output>, output in <case>.log; returns cdt-cpp's
# status.
link() {
   local name="$1" output="$2"
   shift 2
   "$CDT_CPP" declared.cpp -o "$output" "$@" > "$name.log" 2>&1
}

# leftovers <output>: names the files a link into <output> left beside it or in the temporary directory.
leftovers() {
   ls -A "$TMPDIR" | grep '^cdt-ld-' || true
   ls -A "$(dirname "$1")" | grep -F "$(basename "$1").tmp" || true
}

# expect_refused <case> <expected diagnostic> [cdt-cpp flags...]: the link fails with the diagnostic, creates no
# output, and leaves an existing output unchanged.
expect_refused() {
   local name="$1" diagnostic="$2"
   shift 2
   if link "$name" "$name.wasm" "$@"; then
      fail_case "$name" "link succeeded"
   elif ! grep -qF -- "$diagnostic" "$name.log"; then
      fail_case "$name" "no diagnostic '$diagnostic'"
   elif [ -e "$name.wasm" ]; then
      fail_case "$name" "failed link created $name.wasm"
   else
      echo "an earlier module" > "$name.wasm"
      if link "$name" "$name.wasm" "$@"; then
         fail_case "$name" "second link succeeded"
      elif [ "$(cat "$name.wasm" 2>/dev/null)" != "an earlier module" ]; then
         fail_case "$name" "failed link changed the existing $name.wasm"
      elif [ -n "$(leftovers "$name.wasm")" ]; then
         fail_case "$name" "failed link left $(leftovers "$name.wasm" | tr '\n' ' ')"
      else
         pass_case "$name"
      fi
   fi
}

# expect_linked <case> <output> [cdt-cpp flags...]: the link succeeds and leaves no file of its own behind.
expect_linked() {
   local name="$1" output="$2"
   shift 2
   if ! link "$name" "$output" "$@"; then
      fail_case "$name" "link failed"
      return 1
   elif [ -n "$(leftovers "$output")" ]; then
      fail_case "$name" "link left $(leftovers "$output" | tr '\n' ' ')"
      return 1
   fi
}

# The toolchain's cdt.imports does not list declared_function.
expect_refused default_list "$NOT_HOST"

# A list naming declared_function with its type, padded and among comment and blank lines, lets the module import it.
printf '# host functions of a test host\n\n   \n   declared_function\t (param i64) \n' > host.imports
if expect_linked listed listed.wasm -imports="$TMP/host.imports"; then
   if [ -s listed.wasm ]; then pass_case listed; else fail_case listed "link left no module"; fi
fi

# A name on a comment line is not listed.
printf '# declared_function (param i64)\n#declared_function (param i64)\n' > commented.imports
expect_refused comment_line "$NOT_HOST" -imports="$TMP/commented.imports"

# The list's type, not only its name, must match the declaration.
printf 'declared_function (param i32)\n' > other_type.imports
expect_refused other_type \
   "imports env.declared_function as (func (param i64)), but the chain host function is (func (param i32))" \
   -imports="$TMP/other_type.imports"

# A malformed entry fails the link and names its line.
printf '# a comment\ndeclared_function (param i64) (result i65)\n' > malformed.imports
expect_refused malformed_list "malformed.imports:2: unknown value type 'i65'" -imports="$TMP/malformed.imports"

# A symlink to /dev/null as the output receives the module and stays a symlink to /dev/null, with and without the
# post-pass.
for flags in "--allow-names" ""; do
   name="device_output${flags:+_allow_names}"
   ln -s /dev/null "$name"
   # shellcheck disable=SC2086
   if expect_linked "$name" "$name" -imports="$TMP/host.imports" $flags; then
      if [ -L "$name" ] && [ "$(readlink "$name")" = /dev/null ]; then
         pass_case "$name"
      else
         fail_case "$name" "the output is no longer a symlink to /dev/null"
      fi
   fi
done

# A refused link into a symlink to /dev/null leaves the symlink.
ln -s /dev/null refused_device_output
if link refused_device_output refused_device_output; then
   fail_case refused_device_output "link succeeded"
elif [ ! -L refused_device_output ] || [ "$(readlink refused_device_output)" != /dev/null ]; then
   fail_case refused_device_output "the output is no longer a symlink to /dev/null"
elif [ -n "$(leftovers refused_device_output)" ]; then
   fail_case refused_device_output "failed link left $(leftovers refused_device_output | tr '\n' ' ')"
else
   pass_case refused_device_output
fi

exit $fail
