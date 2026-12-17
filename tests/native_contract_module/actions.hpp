#pragma once

#include <cstdint>

/// The actions of the test module, passed as apply's action name.
enum class module_action : uint64_t {
   print_long_double, ///< prints 1.5L
   call_abort,        ///< calls abort() with a live object
   call_std_abort,    ///< calls std::abort() from a function the caller has to unwind through
   print_text,        ///< prints a string, to show that the process still runs actions
   call_member_abort, ///< calls a member function called abort of a separately compiled class
   print_empty        ///< prints an empty string, span and null C string, whose data may be a null pointer
};
