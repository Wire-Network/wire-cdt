# Vendored {fmt} `base.h`

`base.h` is `include/fmt/base.h` from [{fmt}](https://github.com/fmtlib/fmt) **12.0.0**, under the MIT
license with the optional object-code exception reproduced verbatim in [LICENSE](LICENSE).
`base.h` refers to `format.h` for the license text; `format.h` is not vendored, so `LICENSE` is the copy that applies.
It sits next to `base.h` so the staged and installed include tree carries it too.

Contracts use it only for its compile-time format-string check: `sysio::print_fmt` takes a
`fmt::format_string<Args...>`, so a malformed format string or a format spec that does not fit its argument fails
to compile. Contract code never calls an fmt formatting function, and no fmt code reaches the contract's wasm; the
formatting happens on the host (`print_fmt` intrinsic).

It sits beside `sysio/print.hpp` and is staged with the sysiolib headers. `print.hpp` includes it with quotes, which
search the including file's directory first, so an unpatched fmt elsewhere on a contract's include path (a host vcpkg
tree, for example) cannot shadow it. It hides the contract's `FMT_HEADER_ONLY` from `base.h`, which would otherwise
include `format.h`.

## Local patch

Upstream disables `consteval`, and with it the compile-time check, for every libc++ older than 10:

```cpp
#elif FMT_LIBCPP_VERSION && FMT_LIBCPP_VERSION < 10000
#  define FMT_USE_CONSTEVAL 0
```

CDT's libc++ (`libraries/libc++/cdt-libcxx`) reports an old version number, but the compiler is clang 18, whose
`consteval` works. Those two lines are removed; nothing else differs from upstream. `sysio/print.hpp` asserts
`FMT_USE_CONSTEVAL`, so an update that loses the patch, or a pre-C++20 build, fails to compile instead of silently
dropping the check.

When updating, copy the new upstream `base.h`, remove the same gate again, and update the version above.
