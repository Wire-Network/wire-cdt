# Build from Source Instructions

> **Supported platforms:**
>
> - Ubuntu 24.04 LTS on x86_64
> - Ubuntu 26.04 LTS on x86_64
> - macOS on Apple Silicon
>
> Earlier Ubuntu versions are not supported for building Wire CDT from source.
> Intel macOS is not supported.

## Get the Source Code

Clone the repository with submodules:

```bash
git clone --recursive https://github.com/Wire-Network/wire-cdt.git
cd wire-cdt
```

If you already cloned without submodules, initialize them before configuring:

```bash
git submodule update --init --recursive
```

## Install Dependencies

Wire CDT builds with Clang, CMake, Ninja, and vcpkg. Both Ubuntu builders use
LLVM 23.1 packages from `apt.llvm.org`. The macOS builder uses Homebrew LLVM and
LLD with the Xcode Command Line Tools. Using the same host compiler locally
keeps vcpkg binary-cache ABI keys aligned with CI.

### Ubuntu 24.04 and 26.04 x86_64

```bash
sudo apt-get update
sudo apt-get install -y \
  build-essential \
  ccache \
  cmake \
  curl \
  file \
  git \
  gnupg \
  jq \
  libcurl4-openssl-dev \
  libedit-dev \
  libffi-dev \
  libgmp-dev \
  libncurses-dev \
  libssl-dev \
  libtinfo-dev \
  libxml2-dev \
  libzstd-dev \
  ninja-build \
  patchelf \
  python3 \
  python3-dev \
  python3-numpy \
  python3-pip \
  software-properties-common \
  unzip \
  wget \
  zip \
  zlib1g-dev \
  zstd
```

Install LLVM 23.1 from the LLVM APT feed for the host's Ubuntu release.

```bash
. /etc/os-release
sudo wget -qO /usr/share/keyrings/apt-llvm.asc https://apt.llvm.org/llvm-snapshot.gpg.key
printf 'deb [signed-by=/usr/share/keyrings/apt-llvm.asc] https://apt.llvm.org/%s/ llvm-toolchain-%s-23 main\n' \
  "$VERSION_CODENAME" "$VERSION_CODENAME" | sudo tee /etc/apt/sources.list.d/apt-llvm.list
sudo apt-get update
sudo apt-get install -y -t "llvm-toolchain-$VERSION_CODENAME-23" \
  clang-23 llvm-23-dev libclang-23-dev libclang-rt-23-dev lld-23
```

CMake requires matching stable LLVM, Clang, and LLD 23.1.x packages. Tagged CI
builds use `CDT_REQUIRE_RELEASE_LLVM=ON` to check the selected release patch.

### macOS Apple Silicon

Install Xcode Command Line Tools and Homebrew dependencies:

```bash
xcode-select --install

brew install \
  ccache \
  cmake \
  git \
  ninja \
  llvm@23 \
  lld@23 \
  python
```

Wire CDT macOS host binaries are built for Apple Silicon and dynamically link
against the system libc++. Use current Xcode Command Line Tools and a macOS
version supported by the LLVM and LLD bottles used to build the release.

## Bootstrap vcpkg

From the repository root:

```bash
./vcpkg/bootstrap-vcpkg.sh
```

## Configure

From the repository root:

### Ubuntu 24.04 and 26.04 x86_64

```bash
export CC=/usr/bin/clang-23
export CXX=/usr/bin/clang++-23
export CMAKE_MAKE_PROGRAM=/usr/bin/ninja
export VCPKG_TARGET_TRIPLET=x64-linux-release
export VCPKG_HOST_TRIPLET=x64-linux-release
export VCPKG_OVERLAY_TRIPLETS="$PWD/.github/vcpkg-triplets"

cmake -B build -S . -G Ninja \
  -DCMAKE_C_COMPILER="$CC" \
  -DCMAKE_CXX_COMPILER="$CXX" \
  -DCMAKE_MAKE_PROGRAM="$CMAKE_MAKE_PROGRAM" \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/vcpkg/scripts/buildsystems/vcpkg.cmake" \
  -DCMAKE_BUILD_TYPE=Release \
  -DVCPKG_TARGET_TRIPLET="$VCPKG_TARGET_TRIPLET" \
  -DVCPKG_HOST_TRIPLET="$VCPKG_HOST_TRIPLET" \
  -DVCPKG_OVERLAY_TRIPLETS="$VCPKG_OVERLAY_TRIPLETS"
```

For an LLVM package extraction under your home directory, retain the packages'
`usr/lib` and `usr/share/doc` layout. Download the LLVM packages above and their
matching LLVM dependencies using `apt-get download`, then extract the `.deb`
files under one root with `dpkg-deb -x`. Before configuring a fresh build
directory, point the build at that prefix.

```bash
llvm_root="$HOME/.local/opt/llvm-23"
llvm_prefix="$llvm_root/usr/lib/llvm-23"
multiarch="$(dpkg-architecture -qDEB_HOST_MULTIARCH)"
export LD_LIBRARY_PATH="$llvm_prefix/lib:$llvm_root/usr/lib/$multiarch${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export CC="$llvm_prefix/bin/clang"
export CXX="$llvm_prefix/bin/clang++"
```

Use the same Ubuntu CMake command with these compiler paths and add
`-DLLVM_DIR="$llvm_prefix/lib/cmake/llvm"` and
`-DClang_DIR="$llvm_prefix/lib/cmake/clang"`. Set `CDT_PATCHELF` to the full
executable path if PatchELF is also installed outside the system paths.

### macOS Apple Silicon

```bash
llvm_prefix="$(brew --prefix llvm@23)"
lld_prefix="$(brew --prefix lld@23)"
export CC="$llvm_prefix/bin/clang"
export CXX="$llvm_prefix/bin/clang++"
export CMAKE_MAKE_PROGRAM="$(command -v ninja)"
export VCPKG_TARGET_TRIPLET=arm64-osx-release
export VCPKG_HOST_TRIPLET=arm64-osx-release
export VCPKG_OVERLAY_TRIPLETS="$PWD/.github/vcpkg-triplets"

cmake -B build -S . -G Ninja \
  -DCMAKE_C_COMPILER="$CC" \
  -DCMAKE_CXX_COMPILER="$CXX" \
  -DLLVM_DIR="$llvm_prefix/lib/cmake/llvm" \
  -DClang_DIR="$llvm_prefix/lib/cmake/clang" \
  -DCDT_LLD_BIN_DIR="$lld_prefix/bin" \
  -DCMAKE_MAKE_PROGRAM="$CMAKE_MAKE_PROGRAM" \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/vcpkg/scripts/buildsystems/vcpkg.cmake" \
  -DCMAKE_BUILD_TYPE=Release \
  -DVCPKG_TARGET_TRIPLET="$VCPKG_TARGET_TRIPLET" \
  -DVCPKG_HOST_TRIPLET="$VCPKG_HOST_TRIPLET" \
  -DVCPKG_OVERLAY_TRIPLETS="$VCPKG_OVERLAY_TRIPLETS"
```

## Build

```bash
cmake --build build
```

Wire CDT is a large build. If the machine runs out of memory, retry with fewer jobs:

```bash
cmake --build build -- -j 4
```

## Test

```bash
JOBS="$(sysctl -n hw.ncpu 2>/dev/null || getconf _NPROCESSORS_ONLN)"
ctest --test-dir build -j "$JOBS" --output-on-failure
```

## Optional: Enable Integration Tests

Integration tests require a build of [Wire Sysio](https://github.com/Wire-Network/wire-sysio).

After building Wire Sysio, point CMake at its package config and enable integration tests:

```bash
export sysio_DIR=/path/to/wire-sysio/build/lib/cmake/sysio
export CC=/usr/bin/clang-23
export CXX=/usr/bin/clang++-23
export CMAKE_MAKE_PROGRAM=/usr/bin/ninja
export VCPKG_TARGET_TRIPLET=x64-linux-release
export VCPKG_HOST_TRIPLET=x64-linux-release

cmake -B build -S . -G Ninja \
  -DCMAKE_C_COMPILER="$CC" \
  -DCMAKE_CXX_COMPILER="$CXX" \
  -DCMAKE_MAKE_PROGRAM="$CMAKE_MAKE_PROGRAM" \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/vcpkg/scripts/buildsystems/vcpkg.cmake" \
  -DCMAKE_BUILD_TYPE=Release \
  -DVCPKG_TARGET_TRIPLET="$VCPKG_TARGET_TRIPLET" \
  -DVCPKG_HOST_TRIPLET="$VCPKG_HOST_TRIPLET" \
  -DVCPKG_OVERLAY_TRIPLETS="$PWD/.github/vcpkg-triplets" \
  -Dsysio_DIR="$sysio_DIR" \
  -DENABLE_INTEGRATION_TESTS=ON
```

On macOS, use the macOS compiler and `arm64-osx-release` triplets from the
manual macOS configure example above. Integration tests also require a matching
Wire Sysio build.

## Optional: Disable ccache

If ccache causes local build issues:

```bash
export CCACHE_DISABLE=1
```

## Install

After building and testing, install using one of these methods.

### System Packages

Packaging is driven by CPack. Debian and RPM packages are only produced for
Linux builds; the portable tarball builds on Linux and macOS:

> **Before installing: the packages supersede a package named `cdt`** — the deb declares
> `Conflicts`/`Replaces`/`Provides: cdt`, the rpm `Obsoletes`/`Provides: cdt`. Installing can
> therefore *remove* a package-managed AntelopeIO CDT rather than sit beside it. A manually
> installed copy is not removed and will still collide on `cdt-cpp`, `cdt-cc`, `cdt-ld` and
> `cdt-init`; `type -a cdt-cpp` shows every candidate.

Every generator below runs from the build directory:

```bash
cd build
```

Debian/Ubuntu:

```bash
cpack -G DEB                      # wire-cdt_<version>_amd64.deb + wire-cdt-dev_…
sudo apt install ./wire-cdt_*_amd64.deb ./wire-cdt-dev_*_amd64.deb
```

RPM-based destinations. `cpack -G RPM` needs `rpmbuild`, which the Ubuntu builder does not have
by default:

```bash
sudo apt install rpm                        # on the Ubuntu builder
cpack -G RPM                                # wire-cdt-<version>-x86_64.rpm + wire-cdt-dev-…
sudo dnf install ./wire-cdt-*.rpm           # on the RPM-based destination
```

The tarball builds on Linux and macOS alike:

```bash
cpack -G TGZ                           # wire-cdt-<version>-<arch>.tar.gz
cmake --build . --target package-tgz   # same tarball, convenience alias
```

**Install both components.** The base package carries the compiler drivers and the WASM
libraries; `wire-cdt-dev` carries `lib/libnative*.a`, `scripts/gen_native_dispatch.py` and
`share/cdt/native-contract-src/`, which native (host) contract testing needs. Neither pulls in
Python, CMake or a build tool, so on a clean machine also install those — `python3 cmake
build-essential` on Debian/Ubuntu, `python3 cmake gcc-c++ make` on RPM-based systems. Python is
not optional for native testing: `add_native_contract()` generates the contract's dispatcher by
running `gen_native_dispatch.py` under `python3`.


The deb and the rpm use the **distro-toolchain layout** — the same shape
Debian and Fedora use for a bundled compiler (`/usr/lib/llvm-23/…`):

| Path | Contents |
|---|---|
| `/usr/lib/cdt/` | the **entire self-contained toolchain**: `bin/` (all real binaries, including the bundled `clang`, `clang++`, `lld`, `ld.lld`, `opt`, `llc`, `wasm-ld`, `llvm-*`), `lib/`, `include/`, `lib/cmake/cdt/`, `scripts/`, `share/cdt/native-contract-src/`, `cdt.imports` |
| `/usr/bin/<tool>` | symlinks → `../lib/cdt/bin/<tool>`, **public entry points only** — `cdt-cc`, `cdt-cpp`, `cdt-ld`, `cdt-abidiff`, `cdt-init`, `cdt-codegen`, `cdt-protoc`, `cdt-protoc-gen-zpp`, `cdt-pp`, `cdt-wast2wasm`, `cdt-wasm2wast`, `sysio-pp`, `sysio-wast2wasm`, `sysio-wasm2wast` |
| `/usr/lib/cmake/cdt/cdt-config.cmake` | the CMake-default-searched copy → zero-setup `find_package(cdt)` |
| `/usr/share/licenses/wire-cdt/` | license texts |

There is no `/usr/cdt` subtree. The relative layout **inside** `/usr/lib/cdt` is
byte-for-byte the same one the tarball has under `wire-cdt/`.

`bin/` also carries the **binutils aliases** — `cdt-ar`, `cdt-ranlib`, `cdt-nm`,
`cdt-objcopy`, `cdt-objdump`, `cdt-readobj`, `cdt-readelf`, `cdt-strip`, each a
symlink onto its `llvm-*` neighbour. `CDTWasmToolchain.cmake` bakes
`CMAKE_AR`/`CMAKE_RANLIB` to `<root>/bin/cdt-ar` and `<root>/bin/cdt-ranlib`, so
they are required for any `add_library(… STATIC …)` built through the packaged
toolchain. They are deliberately **not** public entry points: nothing invokes
them by name off `PATH`, only through that absolute path, so they stay private
to the home like the `llvm-*` binaries they point at.

**Why the private home:** the toolchain bundles its own LLVM. Installing those
binaries into `/usr/bin` would put `/usr/bin/clang`, `/usr/bin/lld`,
`/usr/bin/llvm-ar` … in direct conflict with the distro's own `clang`, `lld` and
`llvm` packages — either failing the `dpkg`/`rpm` transaction on a file conflict
or silently hijacking the system compiler. Keeping them under `/usr/lib/cdt/bin`
and exposing only the `cdt-*` / `sysio-*` entry points makes that impossible;
`verify-deb.sh` and `verify-rpm.sh` both gate on it explicitly.

Two consequences worth knowing:

- The entry points land on the default `PATH` — `cdt-cpp --version` works with no
  environment setup after `apt install` / `dnf install`. Invoking through the
  symlink is fully supported: the compiler locates `cdt.imports` and its sibling
  LLVM tools by resolving its **own real path**
  (`realpath("/proc/self/exe")` → `/usr/lib/cdt/bin`), not the symlink's.
- `find_package(cdt)` resolves with **no configuration at all** — no
  `CMAKE_PREFIX_PATH`, no `cdt_DIR` — because of the discoverable copy at
  `/usr/lib/cmake/cdt/`. Both copies bake `CDT_ROOT=/usr/lib/cdt`, so every
  `${CDT_ROOT}/…` path lands inside the self-contained home.

```cmake
find_package(cdt REQUIRED)   # nothing else needed with the deb/rpm installed
```

### Portable Tarball

`wire-cdt-<version>-<arch>.tar.gz` (`<arch>` is `x86_64` on Linux,
`macos-arm64` on Apple Silicon) is a **relocatable** toolchain tree rooted at
`wire-cdt/`. Its default location is `/opt/wire-cdt`. The tarball can also be extracted into a
user-writable directory and used alongside a system CDT installation.

```bash
sudo mkdir -p /opt
sudo tar xzf wire-cdt-<version>-<arch>.tar.gz -C /opt   # -> /opt/wire-cdt/
export CMAKE_PREFIX_PATH=/opt/wire-cdt
/opt/wire-cdt/bin/cdt-cpp --version
```

Note what is **not** here: `export PATH=/opt/wire-cdt/bin:$PATH`. Unlike the deb/rpm layout, the
tarball's `bin/` holds the bundled unprefixed `clang`, `clang++`, `lld`, `wasm-ld`, `opt`, `llc`
and `llvm-*`, so putting it on `PATH` shadows the host toolchain. Invoke the drivers by absolute
path, or symlink just the public entry points into a directory of your own.

The tarball carries **both** packaged components, `base` **and** `dev` — so it
includes the native (host) contract-testing payload: `lib/libnative*.a`,
`share/cdt/native-contract-src/` and `scripts/gen_native_dispatch.py`. That is
required rather than optional, because `CDTMacros.cmake` ships in `base` and its
native-test macros reference the first two by `${CDT_ROOT}` path; a base-only
tarball would advertise native contract testing while omitting everything it
needs — and since the tarball is the only macOS artifact, that made native
contract testing unreachable on macOS entirely.

For CMake projects, point `find_package(cdt)` at the extracted tree:

```bash
cmake -B build -S . -DCMAKE_PREFIX_PATH=/opt/wire-cdt
# or, equivalently:
cmake -B build -S . -Dcdt_DIR=/opt/wire-cdt/lib/cmake/cdt
```

Pass the toolchain file from the extracted directory to CMake.

```bash
cmake -B build -S . \
  -DCMAKE_TOOLCHAIN_FILE=/opt/wire-cdt/lib/cmake/cdt/CDTWasmToolchain.cmake
```

Both `find_package(cdt)` and the toolchain file resolve the CDT tree relative
to their own location, so you can extract the tarball into any directory.
Clang, LLD, the LLVM runtime libraries, and Clang resource headers are bundled.
The Linux tarball uses the host glibc, C++ runtime, and `libcurl.so.4`
(`libcurl4t64` on these Ubuntu releases).

### CMake Install

```bash
sudo cmake --install build
```

This is **not** packaging, and it has no distribution-named or `cdt/`
sub-directory layer: the install rules use relative destinations, so everything
lands directly under `CMAKE_INSTALL_PREFIX` — `<prefix>/bin`, `<prefix>/lib`,
`<prefix>/include`, `<prefix>/lib/cmake/cdt`, `<prefix>/cdt.imports`. With
CMake's default prefix that means `/usr/local/bin`, `/usr/local/lib`, … Pass
`-DCMAKE_INSTALL_PREFIX=<dir>` to choose another root.

`lib/cmake/cdt/` is configured **at install time against the prefix actually in
effect**, so `cdt-config.cmake` and `CDTWasmToolchain.cmake` name that prefix and
nothing else — neither packaged root leaks into a plain install:

```bash
cmake --install build --prefix /tmp/cdt-prefix
grep CMAKE_CXX_COMPILER /tmp/cdt-prefix/lib/cmake/cdt/CDTWasmToolchain.cmake
# set(CMAKE_CXX_COMPILER "/tmp/cdt-prefix/bin/cdt-cpp")
```

This works for `--prefix` too, not just the configure-time
`-DCMAKE_INSTALL_PREFIX`, because the prefix is only known once `cmake --install`
runs. `DESTDIR` relocates the output path without changing the baked root, which
stays the logical prefix the files will be read from.

### Use from the Build Directory

The build tree carries the same `lib/cmake/cdt/` subtree an install does, so another project can
consume it in place — no install step at all. Two variables are needed, not one:

```bash
cmake ... \
  -DCMAKE_PREFIX_PATH=/path/to/wire-cdt/build \
  -DCDT_ROOT=/path/to/wire-cdt/build
```

`CMAKE_PREFIX_PATH` is what actually locates `cdt-config.cmake`. `CDT_ROOT` is **not** a
package-root hint for `find_package(cdt)` — CMP0074 spells that `cdt_ROOT`, matching the package
name's case — so on its own it fails with *"Could not find a package configuration file provided
by cdt"*. `-Dcdt_DIR=/path/to/wire-cdt/build/lib/cmake/cdt` works as an alternative to the prefix
path.

Once the config is loaded, `CDT_ROOT` is what selects the in-tree tools: wire-sysio's
`cmake/contract-tools.cmake` calls `find_package(cdt REQUIRED)` first and then uses
`$CDT_ROOT/lib/cmake/cdt/CDTWasmToolchain.cmake` as the contract toolchain file.

For a project that takes the toolchain file directly:

```bash
-DCMAKE_TOOLCHAIN_FILE=/path/to/wire-cdt/build/lib/cmake/cdt/CDTWasmToolchain.cmake
```

Putting `build/bin` on `PATH` also works for invoking the drivers, but note it holds the bundled
unprefixed `clang`, `clang++`, `lld`, `wasm-ld`, `opt`, `llc` and `llvm-*` — unlike the packaged
layout, which keeps them private — so it will shadow the host toolchain:

```bash
export PATH=/path/to/wire-cdt/build/bin:$PATH
```

## Installed Tools

Where the command-line tools land, per install method:

| Install method | Real binaries | On `PATH` |
|---|---|---|
| deb / rpm | `/usr/lib/cdt/bin` | `/usr/bin` symlinks, public entry points only |
| portable tarball (default `/opt`) | `/opt/wire-cdt/bin` | use absolute `cdt-*` paths, or symlink only the public entry points — do **not** add the directory, it holds the bundled `clang`/`lld`/`llvm-*` |
| `cmake --install` (default prefix) | `/usr/local/bin` | already on `PATH` |

Primary CDT tools:

- `cdt-abidiff`
- `cdt-cc`
- `cdt-codegen`
- `cdt-cpp`
- `cdt-init`
- `cdt-ld`
- `cdt-protoc`
- `cdt-protoc-gen-zpp`
- `sysio-pp`
- `sysio-wasm2wast`
- `sysio-wast2wasm`

The install also includes the host LLVM tools that the CDT drivers invoke at
runtime:

- `clang`
- `clang++`
- `ld.lld`
- `llc`
- `lld`
- `llvm-ar`
- `llvm-nm`
- `llvm-objcopy`
- `llvm-objdump`
- `llvm-ranlib`
- `llvm-readelf`
- `llvm-readobj`
- `llvm-strip`
- `opt`
- `wasm-ld`

These LLVM tools are copied into the install tree as regular executables, not
as symlinks to the build directory. Keeping them next to the CDT tools makes the
installed CDT toolchain self-contained and prevents `cdt-cc`, `cdt-cpp`, and
`cdt-ld` from accidentally using a different system LLVM version.

The install also places the `sysio_attrs.so` and `sysio_codegen.so` plugins in
the same `bin` directory.

## Uninstall

If installed from a Debian or RPM package:

```bash
sudo apt remove wire-cdt wire-cdt-dev      # deb
sudo dnf remove wire-cdt wire-cdt-dev      # rpm
```

If installed from the portable tarball, remove the extracted tree:

```bash
sudo rm -fr /opt/wire-cdt
```

If installed with CMake (default prefix shown):

```bash
sudo rm -fr /usr/local/lib/cmake/cdt
sudo rm -f  /usr/local/cdt.imports
sudo rm -f  /usr/local/bin/sysio-*
sudo rm -f  /usr/local/bin/cdt-*
```
