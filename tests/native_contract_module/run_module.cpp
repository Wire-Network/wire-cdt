// Loads native contract modules and runs their actions in one process, providing the host functions they call.
// The first module is module.cpp. An aborting action must fail like one in a contract run as WASM, unwinding its
// objects, and leave the process able to run the next action. A long double must arrive in a form the chain decodes,
// and a class member called abort must be called. The other modules are own_fmt.cpp, whose own fmt must format.
#include "actions.hpp"

#include <dlfcn.h>

#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
   /// What the host raises when an action fails.
   struct action_failed : std::runtime_error {
      using std::runtime_error::runtime_error;
   };

   std::string printed_args;         ///< the packed arguments of the last print_fmt call
   int         unwound_objects = 0;  ///< objects the modules reported destroyed
   int         failures        = 0;

   void expect( bool passed, const std::string& what ) {
      std::cout << ( passed ? "passed: " : "FAILED: " ) << what << std::endl;
      failures += passed ? 0 : 1;
   }
}

extern "C" void sysio_assert_message( const char* msg, uint32_t size ) { throw action_failed( std::string( msg, size ) ); }
extern "C" void print_fmt( const char*, uint32_t, const char* args, uint32_t size ) { printed_args.assign( args, size ); }
extern "C" void object_unwound() { ++unwound_objects; }

using apply_function = void ( * )( uint64_t, uint64_t, uint64_t );

/// Loads a module and returns its apply, or ends the program.
apply_function load_apply( const char* path ) {
   void* module = dlopen( path, RTLD_LAZY | RTLD_LOCAL );
   if ( module == nullptr ) {
      std::cerr << "cannot load the module: " << dlerror() << std::endl;
      std::exit( 1 );
   }
   const auto apply = reinterpret_cast<apply_function>( dlsym( module, "apply" ) );
   if ( apply == nullptr ) {
      std::cerr << "the module has no apply: " << dlerror() << std::endl;
      std::exit( 1 );
   }
   return apply;
}

int main( int argc, char** argv ) {
   if ( argc < 2 ) {
      std::cerr << "usage: run_module MODULE [OWN_FMT_MODULE...]" << std::endl;
      return 1;
   }
   const apply_function apply = load_apply( argv[1] );
   const auto run = [&]( module_action action ) { apply( 0, 0, static_cast<uint64_t>( action ) ); };

   const auto expect_abort = [&]( module_action action, int objects, const std::string& what ) {
      unwound_objects = 0;
      std::string error = "no failure";
      try {
         run( action );
      } catch ( const action_failed& e ) {
         error = e.what();
      }
      expect( error == "abort() called", what + " fails the action: " + error );
      expect( unwound_objects == objects, what + " unwinds the action's objects" );
      printed_args.clear();
      run( module_action::print_text );
      expect( printed_args.find( "still running" ) != std::string::npos, "an action after " + what + " runs" );
   };
   expect_abort( module_action::call_abort, 1, "abort()" );
   expect_abort( module_action::call_std_abort, 2, "std::abort()" );

   run( module_action::call_member_abort );
   expect( printed_args.find( "member called" ) != std::string::npos, "a member function called abort is called" );

   // Three empty values: tag 9 (string) twice and 11 (bytes), each with a zero length.
   run( module_action::print_empty );
   expect( printed_args == std::string( "\x09\0\x0b\0\x09\0", 6 ), "empty values pack as a zero length" );

   // Tag 5 (f64) and the little-endian double, or tag 6 (f128) and the little-endian binary128.
   run( module_action::print_long_double );
   const std::string as_double( "\x05\0\0\0\0\0\0\xf8\x3f", 9 );
   const std::string as_binary128( "\x06\0\0\0\0\0\0\0\0\0\0\0\0\0\x80\xff\x3f", 17 );
   expect( printed_args == as_double || printed_args == as_binary128, "a long double packs in a form the chain decodes" );

   for ( int i = 2; i < argc; ++i ) {
      const apply_function own_fmt_apply = load_apply( argv[i] );
      printed_args.clear();
      own_fmt_apply( 0, 0, 42 );
      expect( printed_args.find( "own fmt [  42]" ) != std::string::npos, std::string( argv[i] ) + " formats" );
   }
   return failures == 0 ? 0 : 1;
}
