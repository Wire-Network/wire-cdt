// A contract that uses its own fmt as header-only defines FMT_HEADER_ONLY, as linking fmt::fmt-header-only does. The
// CDT's bundled compile-time checker must neither follow it nor change it.
#define FMT_HEADER_ONLY 1
#include <sysio/print.hpp>

#if !defined(FMT_HEADER_ONLY) || FMT_HEADER_ONLY != 1
#error "sysio/print.hpp changed the contract's FMT_HEADER_ONLY"
#endif

extern "C" void apply( uint64_t a, uint64_t, uint64_t ) {
   sysio::print_fmt( "{:>8}", a );
}
