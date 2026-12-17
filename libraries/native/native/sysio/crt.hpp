#pragma once
#include <setjmp.h>

/// Tells the compiler that setjmp returns twice, which it no longer knows by itself: the native build passes
/// -fno-builtin. Without it, a local variable can lose its value by the second return.
extern "C" __attribute__((returns_twice)) int setjmp( jmp_buf );

#include <string>
#include <string_view>

namespace sysio { namespace cdt {
   /// The size of the heap the native tester maps for a test's linear memory: the most memory can grow to.
   inline constexpr size_t native_heap_size = 100 * 1024 * 1024;

   /// The size of a WebAssembly page.
   inline constexpr size_t wasm_page_size = 64 * 1024;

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
    *  Decodes the packed arguments (`<sysio/print.h>`) and formats them with the fmt version the chain uses, so the
    *  text is the one a node prints. Like the chain, a bad format or argument stops formatting and appends
    *  `<print_fmt error: REASON>`, within the chain's limits (see `<sysio/print.h>`). An `f128` argument is formatted
    *  as a `double`.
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

   /// The native `memory.size`: the pages of linear memory.
   size_t _current_memory();

   /// The native `memory.grow`: adds `size` pages and returns the page count before them. Aborts past
   /// `sysio::cdt::native_heap_size`.
   size_t _grow_memory(size_t size);
}
