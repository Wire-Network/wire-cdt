#pragma once
#include <setjmp.h>

#include <string>
#include <string_view>

namespace sysio { namespace cdt {
   enum output_stream_kind {
      std_out,
      std_err,
      none
   };
   class output_stream {
      static constexpr size_t initial_size = 1024 * 4;
      std::string output;

      public:
      output_stream() { output.reserve(initial_size); }
      const std::string& to_string() const { return output; }
      const char* get() const { return output.c_str(); }
      size_t index() const { return output.size(); }
      void push(char c) { output.push_back(c); }
      void clear() { output.clear(); }
   };

   /**
    *  Formats one `print_fmt` call the way the native tester's default console prints it.
    *
    *  Decodes the packed arguments (`<sysio/print.h>`) and formats them with the `std::format` subset the tester
    *  supports: automatic and manual argument indexing, `{{`/`}}`, fill and alignment, sign, `#`, `0`, width and
    *  precision (also dynamic), and the presentation types for integers (`d x X b B o c`), floating point
    *  (`e E f F g G`), strings (`s ?`), `bool` and `char`. Like the chain, a bad format or argument stops formatting
    *  and appends `<print_fmt error: REASON>`, within the chain's limits (a 64 KiB format string, 128 arguments,
    *  32 KiB of `bytes` arguments in total, width and precision up to 1024, 64 KiB of output with the marker).
    *
    *  Floating point defaults to the shortest decimal that reads back as the same value, with fmt's choice between
    *  fixed and exponent notation. An `f128` argument holds the native build's `long double` and is formatted as a
    *  `double`, as the chain formats wasm's.
    *
    *  @param fmt - the format string
    *  @param args - the packed arguments
    *  @return the text the call prints
    */
   std::string format_print_fmt(std::string_view fmt, std::string_view args);
}} //ns sysio::cdt

extern sysio::cdt::output_stream std_out;
extern sysio::cdt::output_stream std_err;
extern "C" jmp_buf* ___env_ptr;
extern "C" char*    ___heap_ptr;

extern "C" {
   void __set_env_test();
   void __reset_env();
   void _prints_l(const char* cstr, uint32_t len, uint8_t which);
   void _prints(const char* cstr, uint8_t which);
}
