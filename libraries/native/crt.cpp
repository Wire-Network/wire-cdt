#include <sysio/name.hpp>
#include <sysio/action.hpp>
#include "native/sysio/intrinsics.hpp"
#include "native/sysio/crt.hpp"
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <stdio.h>
#include <setjmp.h>

sysio::cdt::output_stream std_out;
sysio::cdt::output_stream std_err;

extern "C" {
   int main(int, char**);
   char* _mmap();

   static jmp_buf env;
   static jmp_buf test_env;
   static volatile int jmp_ret;
   jmp_buf* ___env_ptr = &env;
   char* ___heap;
   char* ___heap_ptr;
   char* ___heap_base_ptr;
   size_t ___pages;
   void ___putc(char c);
   bool ___disable_output;
   bool ___has_failed;
   bool ___earlier_unit_test_has_failed;

   void* __get_heap_base() {
      return ___heap_base_ptr;
   }

   size_t _current_memory() {
      return ___pages;
   }

   size_t _grow_memory(size_t size) {
      using sysio::cdt::native_heap_size;
      using sysio::cdt::wasm_page_size;
      if (size > native_heap_size / wasm_page_size - ___pages)
         sysio::check(false, "__builtin_wasm_grow_memory");
      const size_t old_pages = ___pages;
      ___heap_ptr += size * wasm_page_size;
      ___pages += size;
      return old_pages;
   }

   void _prints_l(const char* cstr, uint32_t len, uint8_t which) {
      for (int i=0; i < len; i++) {
         if (which == sysio::cdt::output_stream_kind::std_out)
            std_out.push(cstr[i]);
         else if (which == sysio::cdt::output_stream_kind::std_err)
            std_err.push(cstr[i]);
         if (!___disable_output)
            ___putc(cstr[i]);
      }
   }

   void _prints(const char* cstr, uint8_t which) {
      for (int i=0; cstr[i] != '\0'; i++) {
         if (which == sysio::cdt::output_stream_kind::std_out)
            std_out.push(cstr[i]);
         else if (which == sysio::cdt::output_stream_kind::std_err)
            std_err.push(cstr[i]);
         if (!___disable_output)
            ___putc(cstr[i]);
      }
   }

   void __set_env_test() {
      ___env_ptr = &test_env;
   }
   void __reset_env() {
      ___env_ptr = &env;
   }

   int _wrap_main(int argc, char** argv) {
      using namespace sysio::native;
      int ret_val = 0;
      ___heap = _mmap();
      ___heap_ptr = ___heap;
      ___heap_base_ptr = ___heap;
      ___pages = 1;
      ___disable_output = false;
      ___has_failed = false;
      ___earlier_unit_test_has_failed = false;

      // The default console: format each print_fmt call the way the tester decodes it, onto std_out.
      intrinsics::set_intrinsic<intrinsics::print_fmt>([](const char* fmt, uint32_t fmt_len, const char* args,
                                                          uint32_t args_len) {
            const std::string text = sysio::cdt::format_print_fmt( { fmt, fmt_len }, { args, args_len } );
            _prints_l(text.data(), text.size(), sysio::cdt::output_stream_kind::std_out);
         });

      jmp_ret = setjmp(env);
      if (jmp_ret == 0) {
         ret_val = main(argc, argv);
      } else {
         ret_val = -1;
      }
      return ret_val;
   }

   extern "C" void* memset(void*, int, size_t);
   extern "C" void __bzero(void* to, size_t cnt) {
      char* cp{static_cast<char*>(to)};
      while (cnt--) *cp++ = 0;
   }
}
