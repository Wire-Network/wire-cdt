// The calls sysio::print_fmt and sysio::print must accept: every argument tag, the CDT types that print as names,
// bytes or strings, the std::format spec forms, escaped braces, and fmt::runtime for a format checked only on the
// chain. compile-fail/print_fmt_format_check.cpp holds the calls they must reject.
#include <sysio/sysio.hpp>
#include <sysio/asset.hpp>
#include <sysio/fixed_bytes.hpp>

#include <span>
#include <string>
#include <string_view>

extern "C" void apply(uint64_t a, uint64_t b, uint64_t) {
   std::string s = "x";
   char buffer[8] = "buf";
   const uint8_t raw[4] = { 1, 2, 3, 4 };
   sysio::print_fmt("{} {:>12} {:#x} {:.3f} {:+}", a, std::string_view(s), 255u, 3.14, -7);
   sysio::print_fmt("{0} {1} {0}", a, s);
   sysio::print_fmt("{:{}} {:.{}f}", a, 10, 2.5, 1);
   sysio::print_fmt("{} {:x}", static_cast<__int128>(a), static_cast<unsigned __int128>(b));
   sysio::print_fmt("{:e} {} {}", 1.5f, 2.5, static_cast<long double>(a));
   sysio::print_fmt("{} {:c} {:?} {:d}", true, 'x', std::string_view(s), static_cast<int8_t>(b));
   sysio::print_fmt("{} {} {}", "literal", buffer, s.c_str());
   sysio::print_fmt("{:>13} {:<20}", sysio::name{a}, sysio::checksum256());
   sysio::print_fmt("{}", std::span<const uint8_t>(raw));
   sysio::print_fmt("{} {} {}", sysio::asset(1, sysio::symbol("SYS", 4)), sysio::symbol("SYS", 4),
                    sysio::extended_asset(sysio::asset(1, sysio::symbol("SYS", 4)), sysio::name{b}));
   sysio::print_fmt("{:L}", a);  // accepted; the chain ignores the locale flag
   sysio::print_fmt("plain {{braces}}");
   sysio::print_fmt(fmt::runtime(s), a);
   sysio::print("a=", a, " name=", sysio::name{b}, ' ', true);
   sysio::cout << "b=" << b;
}
