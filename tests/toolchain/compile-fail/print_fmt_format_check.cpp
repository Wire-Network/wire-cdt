// sysio::print_fmt checks its format string against the argument types at compile time (fmt's consteval
// format_string), and rejects argument types the print_fmt wire format has no tag for. Each CASE is one call the
// check must reject; compile-pass/print_fmt_valid.cpp holds the calls it must accept.
#include <sysio/sysio.hpp>

#include <string>
#include <string_view>

namespace {
   struct opaque {};
   enum class color { red };
}

extern "C" void apply(uint64_t a, uint64_t, uint64_t) {
   std::string s = "x";
#if CASE == 1
   sysio::print_fmt("{} {}", a);                   // a field without an argument
#elif CASE == 2
   sysio::print_fmt("{:d}", std::string_view(s));  // an integer spec on a string
#elif CASE == 3
   sysio::print_fmt("{0} {}", a, a);               // manual and automatic indexing mixed
#elif CASE == 4
   sysio::print_fmt("{:.3}", a);                   // a precision on an integer
#elif CASE == 5
   sysio::print_fmt("{", a);                       // an unterminated field
#elif CASE == 6
   sysio::print_fmt("{:x}", sysio::name{a});       // a name prints as a string: no integer spec
#elif CASE == 7
   sysio::print_fmt("unbalanced }");               // a lone closing brace
#elif CASE == 8
   sysio::print_fmt("{}", opaque{});               // no print_fmt tag
#elif CASE == 9
   sysio::print_fmt("{}", color::red);             // an enum: cast it
#elif CASE == 10
   sysio::print_fmt("{}", &a);                     // a pointer that is not a string
#elif CASE == 11
   sysio::print(opaque{});                         // neither a print_fmt argument nor a print() member
#elif CASE == 12
   sysio::print("value ", opaque{});               // nor a print() function in its namespace
#endif
}
