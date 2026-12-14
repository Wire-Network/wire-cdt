# Bundled {fmt} formatting code

`format.h` and `format-inl.h` from the {fmt} version that
[`sysiolib/core/sysio/fmt`](../../sysiolib/core/sysio/fmt/README.md) bundles, renamed the same way. Only the native
tester's `print_fmt.cpp` includes them, to print what a node prints. They are not staged: contracts do not use them.
