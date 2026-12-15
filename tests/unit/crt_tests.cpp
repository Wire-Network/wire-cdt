/**
 *  @file
 *  @copyright defined in sysio.cdt/LICENSE.txt
 */

#include <cstdint>
#include <cstdio>
#include <string>

#include <sysio/tester.hpp>
#include <sysio/crt.hpp>

using sysio::cdt::output_stream;

SYSIO_TEST_BEGIN(output_stream_push)
   std_err.clear();
   const char* msg = "abc";
   _prints(msg, sysio::cdt::output_stream_kind::std_err);
   CHECK_EQUAL(std_err.to_string(), "abc");
   CHECK_EQUAL(std_err.index(), 3);

   std_err.clear();
   const char* msg2 = "";
   _prints(msg2, sysio::cdt::output_stream_kind::std_err);
   CHECK_EQUAL(std_err.to_string(), "");
   CHECK_EQUAL(std_err.index(), 0);

   std_err.clear();
SYSIO_TEST_END

SYSIO_TEST_BEGIN(output_stream_push_overflow)
   std_err.clear();
   const auto initial_capacity = std_err.to_string().capacity();
   CHECK_EQUAL(std_err.index(), 0);

   std::string large_msg(initial_capacity + 1, 'x');

   _prints(large_msg.c_str(), sysio::cdt::output_stream_kind::std_err);
   CHECK_EQUAL(std_err.to_string().capacity() >= large_msg.size(), true);
   CHECK_EQUAL(std_err.index(), large_msg.size());

   std_err.clear();
SYSIO_TEST_END

SYSIO_TEST_BEGIN(output_stream_get_and_push)
   std_err.clear();
   std::string example_msg("abcdef");

   _prints(example_msg.c_str(), sysio::cdt::output_stream_kind::std_err);
   CHECK_EQUAL(strcmp(std_err.get(), "abcdef") , 0);

   std_err.push('g');
   CHECK_EQUAL(strcmp(std_err.get(), "abcdefg") , 0);

   std_err.clear();
SYSIO_TEST_END

SYSIO_TEST_BEGIN(grow_memory_adds_pages_up_to_the_heap)
   using sysio::cdt::native_heap_size;
   using sysio::cdt::wasm_page_size;
   const size_t pages = _current_memory();
   CHECK_EQUAL(_grow_memory(2), pages);
   CHECK_EQUAL(_current_memory(), pages + 2);
   CHECK_EQUAL(_grow_memory(0), pages + 2);

   const size_t room = native_heap_size / wasm_page_size - _current_memory();
   CHECK_ASSERT("__builtin_wasm_grow_memory", [](size_t size) { _grow_memory(size); }, room + 1);
   CHECK_EQUAL(_current_memory(), pages + 2);
   CHECK_EQUAL(_grow_memory(room), pages + 2);
   CHECK_EQUAL(_current_memory(), native_heap_size / wasm_page_size);
   CHECK_ASSERT("__builtin_wasm_grow_memory", [](size_t size) { _grow_memory(size); }, size_t{1});
SYSIO_TEST_END

int main(int argc, char* argv[]) {
   bool verbose = false;
   if( argc >= 2 && std::strcmp( argv[1], "-v" ) == 0 ) {
      verbose = true;
   }
   silence_output(!verbose);

   SYSIO_TEST(output_stream_push)
   SYSIO_TEST(output_stream_push_overflow)
   SYSIO_TEST(output_stream_get_and_push)
   SYSIO_TEST(grow_memory_adds_pages_up_to_the_heap)
   return has_failed();
}
