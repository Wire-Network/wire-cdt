// A contract that formats with a fmt of its own, header-only. Built twice, with that fmt included before and after
// sysio/print.hpp: either one must find the whole of its own fmt. See run_module.cpp.
#ifdef OWN_FMT_FIRST
#include <fmt/base.h>
#include <sysio/print.hpp>
#else
#include <sysio/print.hpp>
#include <fmt/base.h>
#endif

extern "C" __attribute__((visibility("default"))) void apply( uint64_t, uint64_t, uint64_t action ) {
   char text[16] = {};
   fmt::format_to_n( text, sizeof( text ) - 1, "own fmt [{:>4}]", action );
   sysio::print_fmt( "{}", text );
}
