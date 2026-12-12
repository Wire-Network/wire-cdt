#pragma once

/**
 * @file
 * Make abort() fail the action in a native contract module, as it does in a contract compiled to WASM.
 * add_native_contract() force-includes this header after <cstdlib>.
 *
 * The C library's abort() ends the whole process. Defining another one in the module is not enough: the C library
 * declares abort() as non-throwing, so a caller with live objects would still end the process instead of unwinding.
 * The name is therefore redirected to a function that may throw, for abort() and std::abort() alike.
 */

#include <cstdint>
#include <cstdlib>

#include "check.hpp"

/// Fails the action with the message abort() gives in WASM.
[[noreturn]] inline void sysio_native_abort() {
   using sysio::internal_use_do_not_use::abort_message;
   sysio::internal_use_do_not_use::sysio_assert_message( abort_message.data(), abort_message.size() );
}

namespace std {
   using ::sysio_native_abort;
}

#define abort sysio_native_abort
