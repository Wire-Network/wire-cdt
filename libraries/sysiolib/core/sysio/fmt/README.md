# Bundled {fmt} `base.h`

`base.h` is `include/fmt/base.h` from [{fmt}](https://github.com/fmtlib/fmt) **12.0.0**, under the MIT license with the
optional object-code exception reproduced in [LICENSE](LICENSE), which is staged and installed with it.

Contracts use it only for its compile-time format-string check: `sysio::print_fmt` takes a
`sysio_fmt::format_string<Args...>`, so a malformed format string or a format spec that does not fit its argument fails
to compile. No fmt code reaches the contract's wasm; the host formats (`print_fmt` intrinsic).

The native tester formats with the same version: `libraries/native/fmt` holds its `format.h` and `format-inl.h`.

## Changes from upstream

Every name is the CDT's own, so a contract can use another fmt beside `sysio/print.hpp`, in any include order: the
namespace is `sysio_fmt`, and the macros, include guards among them, start with `SYSIO_FMT_`. All three files are
renamed the same way:

```bash
sed -e 's/FMT_/SYSIO_FMT_/g' -e 's/\bfmt\b/sysio_fmt/g' -e 's|#include "base.h"|#include <sysio/fmt/base.h>|'
```

`base.h` has one more change. Upstream disables `consteval`, and with it the compile-time check, for every libc++ older
than 10:

```cpp
#elif FMT_LIBCPP_VERSION && FMT_LIBCPP_VERSION < 10000
#  define FMT_USE_CONSTEVAL 0
```

The CDT's libc++ (`libraries/libc++/cdt-libcxx`) reports an old version number, but the compiler is clang 18, whose
`consteval` works. Those two lines are removed. `sysio/print.hpp` asserts `SYSIO_FMT_USE_CONSTEVAL`, so an update that
loses the change, or a pre-C++20 build, fails to compile instead of silently dropping the check.

## Updating

Use the version wire-sysio formats `print_fmt` with. Run the command above on the new `base.h`, `format.h` and
`format-inl.h`, remove the `consteval` lines again, and update the version above.
