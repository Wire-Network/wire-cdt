#!/usr/bin/env bash
# Build the wire-sysio libraries the CDT integration tests link: the sysio_testing target and its dependencies.
# The result is a wire-sysio build tree that find_package(sysio) resolves through <build-dir>/lib/cmake/sysio.
#
# Usage: build-sysio-tester.sh <wire-sysio-source-dir> <build-dir> <jobs> [extra cmake args...]
#
# The configuration follows wire-sysio's own CI build: Release, the x64-linux-release vcpkg triplets, and the
# committed contract artifacts. The extra arguments are appended to the configure command, so they override the
# defaults below.
#
# Environment:
#   CC, CXX               (required) compilers
#   CCACHE_DIR            ccache directory for the wire-sysio objects
#   VCPKG_BINARY_SOURCES  vcpkg binary cache for wire-sysio's dependencies
#   VCPKG_TARGET_TRIPLET  default x64-linux-release
#   VCPKG_HOST_TRIPLET    default VCPKG_TARGET_TRIPLET
set -euo pipefail

die() {
   echo "::error::$*" >&2
   exit 1
}

[[ $# -ge 3 ]] || die "usage: build-sysio-tester.sh <wire-sysio-source-dir> <build-dir> <jobs> [extra cmake args...]"
source_dir="$(cd "$1" && pwd)"
build_dir="$2"
jobs="$3"
shift 3

[[ -n "${CC:-}" ]] || die "CC is not set"
[[ -n "${CXX:-}" ]] || die "CXX is not set"
target_triplet="${VCPKG_TARGET_TRIPLET:-x64-linux-release}"
host_triplet="${VCPKG_HOST_TRIPLET:-$target_triplet}"

"$source_dir/vcpkg/bootstrap-vcpkg.sh"

# Configuring installs wire-sysio's vcpkg dependencies. Their objects stay out of the ccache, which holds only
# wire-sysio's own: the vcpkg binary cache already keeps the built ports. --clean-after-build drops each port's
# build tree once it is installed, which keeps a cold dependency build within the runner's disk.
CCACHE_DISABLE=1 cmake -B "$build_dir" -S "$source_dir" -G Ninja \
   -DCMAKE_C_COMPILER="$CC" \
   -DCMAKE_CXX_COMPILER="$CXX" \
   -DCMAKE_TOOLCHAIN_FILE="$source_dir/vcpkg/scripts/buildsystems/vcpkg.cmake" \
   -DCMAKE_BUILD_TYPE=Release \
   -DVCPKG_TARGET_TRIPLET="$target_triplet" \
   -DVCPKG_HOST_TRIPLET="$host_triplet" \
   -DVCPKG_OVERLAY_TRIPLETS="$source_dir/.github/vcpkg-triplets" \
   -DVCPKG_INSTALL_OPTIONS=--clean-after-build \
   -DBUILD_SYSTEM_CONTRACTS=OFF \
   -DBUILD_TEST_CONTRACTS=OFF \
   -DBUILD_OPP_BUNDLES=OFF \
   -DENABLE_CCACHE=ON \
   "$@"

cmake --build "$build_dir" --target sysio_testing -- -j "$jobs"

ccache --show-stats || true
