/**
 *  @file
 *  @copyright defined in sysio.cdt/LICENSE.txt
 */

#include <cstdlib>
#include <string>
#include <type_traits>

#include <sysio/sysio.hpp>
#include <sysio/tester.hpp>

using std::move;
using std::string;

using sysio::check;

// Definitions in `sysio.cdt/libraries/sysiolib/system.hpp`
SYSIO_TEST_BEGIN(system_test)
   // ------------------------------------
   // inline void check(bool, const char*)
   CHECK_ASSERT( "asserted", []() { const char* str{"asserted"}; check(false, str);} );

   // --------------------------------------
   // inline void check(bool, const string&)
   CHECK_ASSERT( "asserted", []() { const string str{"asserted"}; check(false, str);} );

   // ---------------------------------------
   // inline void check(bool, const string&&)
   CHECK_ASSERT( "asserted", []() { const string str{"asserted"}; check(false, move(str));} );

   // --------------------------------------------
   // inline void check(bool, const char*, size_t)
   CHECK_ASSERT( "assert", []() { const char* str{"asserted"}; check(false, str, 6);} );

   // ----------------------------------------------
   // inline void check(bool, const string&, size_t)
   CHECK_ASSERT( "assert", []() { const string str{"asserted"}; check(false, str, 6);} );

   // ---------------------------------
   // inline void check(bool, uint64_t)
   CHECK_ASSERT("1", []() { check(false, 1);} );
   CHECK_ASSERT("100", []() { check(false, 100);} );
   CHECK_ASSERT("18446744073709551615", []() { check(false, 18446744073709551615ULL);} );
   CHECK_ASSERT("18446744073709551615", []() { check(false, -1ULL);} );

   // -----------------------------------------------------------
   // The predicate is a bool, so a non-zero bitwise result passes
   volatile uint32_t flags = 12;
   check( flags & 4, "flag not set" );
   CHECK_ASSERT( "flag not set", [&]() { check( flags & 2, "flag not set" ); } );

   // ------------------------------------------------------------------------
   // check(true, ...) never reads the message; a null message is an empty one
   check( true, static_cast<const char*>( nullptr ) );
   CHECK_ASSERT( "", []() { check( false, static_cast<const char*>( nullptr ) ); } );

   // ----------------------------------------------------------------------
   // The host functions take no predicate: they abort unconditionally
   using namespace sysio::internal_use_do_not_use;
   typedef void ( *assert_message_fn )( const char*, uint32_t ) __attribute__((noreturn));
   typedef void ( *assert_code_fn )( uint64_t ) __attribute__((noreturn));
   static_assert( std::is_same_v<decltype(&sysio_assert_message), assert_message_fn> );
   static_assert( std::is_same_v<decltype(&sysio_assert_code), assert_code_fn> );
   CHECK_ASSERT( "unconditional", []() { sysio_assert_message( "unconditional", 13 ); } );
   CHECK_ASSERT( "42", []() { sysio_assert_code( 42 ); } );

   // -----------------------------------------------------------------
   // libc's abort() fails the action with the CDT's message
   CHECK_ASSERT( "abort() called", []() { std::abort(); } );
SYSIO_TEST_END

int main(int argc, char* argv[]) {
   bool verbose = false;
   if( argc >= 2 && std::strcmp( argv[1], "-v" ) == 0 ) {
      verbose = true;
   }
   silence_output(!verbose);

   SYSIO_TEST(system_test);
   return has_failed();
}
