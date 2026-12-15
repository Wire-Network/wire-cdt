// A contract run as a native module. See run_module.cpp.
#include "actions.hpp"
#include "session.hpp"

#include <sysio/print.hpp>

#include <cstdlib>
#include <span>
#include <string>
#include <string_view>

/// Reports one object destroyed while an action unwound. The program that loads the module provides it, as the node
/// provides host functions: since CDT's native modules export only apply, the program cannot read a module variable.
extern "C" void object_unwound();

namespace {
   /// Reports its destruction.
   struct live_object {
      ~live_object() { object_unwound(); }
   };

   [[noreturn]] void abort_in_callee() {
      live_object inner;
      std::abort();
   }
}

extern "C" __attribute__((visibility("default"))) void apply( uint64_t, uint64_t, uint64_t action ) {
   switch ( static_cast<module_action>( action ) ) {
      case module_action::print_long_double:
         sysio::print_fmt( "{}", 1.5L );
         break;
      case module_action::call_abort: {
         live_object object;
         abort();
      }
      case module_action::call_std_abort: {
         live_object outer;
         abort_in_callee();
      }
      case module_action::print_text:
         sysio::print( "still running" );
         break;
      case module_action::call_member_abort: {
         session s;
         s.abort();
         sysio::print( s.aborted() ? "member called" : "member not called" );
         break;
      }
      case module_action::print_empty:
         sysio::print_fmt( "{}{}{}", std::string_view(), std::span<const char>(), static_cast<const char*>( nullptr ) );
         break;
   }
}
