#include <cstdint>

/// The one symbol a native module exports; lld rejects the export list of a module that lacks it.
extern "C" void apply(uint64_t, uint64_t, uint64_t) {}
