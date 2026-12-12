// Loads the native contract module given on the command line and runs its actions in one process, providing the host
// functions they call. An aborting action must fail like one in a contract run as WASM, unwinding its objects, and leave
// the process able to run the next action. A long double must arrive in a form the chain decodes.
#include "actions.hpp"

#include <dlfcn.h>

#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
   /// What the host raises when an action fails.
   struct action_failed : std::runtime_error {
      using std::runtime_error::runtime_error;
   };

   std::string printed_args; ///< the packed arguments of the last print_fmt call
   int         failures = 0;

   void expect( bool passed, const std::string& what ) {
      std::cout << ( passed ? "passed: " : "FAILED: " ) << what << std::endl;
      failures += passed ? 0 : 1;
   }
}

extern "C" void sysio_assert_message( const char* msg, uint32_t size ) { throw action_failed( std::string( msg, size ) ); }
extern "C" void print_fmt( const char*, uint32_t, const char* args, uint32_t size ) { printed_args.assign( args, size ); }

int main( int argc, char** argv ) {
   void* module = argc == 2 ? dlopen( argv[1], RTLD_LAZY | RTLD_LOCAL ) : nullptr;
   if ( module == nullptr ) {
      std::cerr << "cannot load the module: " << dlerror() << std::endl;
      return 1;
   }
   const auto apply   = reinterpret_cast<void ( * )( uint64_t, uint64_t, uint64_t )>( dlsym( module, "apply" ) );
   const auto unwound = static_cast<int*>( dlsym( module, "unwound" ) );
   const auto run     = [&]( module_action action ) { apply( 0, 0, static_cast<uint64_t>( action ) ); };

   const auto expect_abort = [&]( module_action action, int objects, const std::string& what ) {
      *unwound = 0;
      std::string error = "no failure";
      try {
         run( action );
      } catch ( const action_failed& e ) {
         error = e.what();
      }
      expect( error == "abort() called", what + " fails the action: " + error );
      expect( *unwound == objects, what + " unwinds the action's objects" );
      printed_args.clear();
      run( module_action::print_text );
      expect( printed_args.find( "still running" ) != std::string::npos, "an action after " + what + " runs" );
   };
   expect_abort( module_action::call_abort, 1, "abort()" );
   expect_abort( module_action::call_std_abort, 2, "std::abort()" );

   // Tag 5 (f64) and the little-endian double, or tag 6 (f128) and the little-endian binary128.
   run( module_action::print_long_double );
   const std::string as_double( "\x05\0\0\0\0\0\0\xf8\x3f", 9 );
   const std::string as_binary128( "\x06\0\0\0\0\0\0\0\0\0\0\0\0\0\x80\xff\x3f", 17 );
   expect( printed_args == as_double || printed_args == as_binary128, "a long double packs in a form the chain decodes" );
   return failures == 0 ? 0 : 1;
}
