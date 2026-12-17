#pragma once

/**
 * @file
 * Make abort() fail the action in a native contract module, as it does in a contract compiled to WASM.
 * add_native_contract() force-includes this header before any other that includes <cstdlib>.
 *
 * The C library's abort() ends the whole process. Defining another one in the module is not enough: the C library
 * declares abort() as non-throwing, so a caller with live objects would still end the process instead of unwinding.
 * The C library's declaration therefore gets another name, and abort() and std::abort() become the function below. A
 * class member or a function in another namespace may still be called abort.
 */

#if defined(_GLIBCXX_CSTDLIB) || defined(_LIBCPP_CSTDLIB) || defined(_STDLIB_H) || defined(_STDLIB_H_)
#error "sysio/native_abort.hpp has to come before any header that includes <stdlib.h>"
#endif

/// Fails the action with the message abort() gives in WASM.
[[noreturn]] inline void abort();

#define abort sysio_libc_abort
#include <cstdlib>
#undef abort

namespace std {
   using ::abort;
}

#include "check.hpp"

[[noreturn]] inline void abort() {
   using sysio::internal_use_do_not_use::abort_message;
   sysio::internal_use_do_not_use::sysio_assert_message( abort_message.data(), abort_message.size() );
}
