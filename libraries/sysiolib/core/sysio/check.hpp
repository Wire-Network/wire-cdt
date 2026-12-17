/**
 *  @file
 *  @copyright defined in eos/LICENSE
 */
#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>

namespace sysio {

   namespace internal_use_do_not_use {
      extern "C" {
         /// Aborts the action with `msg`; never returns. The chain keeps the first 1024 bytes.
         __attribute__((sysio_wasm_import, noreturn))
         void sysio_assert_message( const char* msg, uint32_t msg_len );

         /// Aborts the action with an error code; never returns.
         __attribute__((sysio_wasm_import, noreturn))
         void sysio_assert_code( uint64_t code );
      }

      /// Fails the action with a null-terminated message. Out of line, so that a check costs its caller one call and
      /// small functions with a check in them stay small enough to inline.
      [[noreturn, gnu::cold, gnu::noinline]] inline void check_failed( const char* msg ) {
         sysio_assert_message( msg, msg != nullptr ? std::strlen( msg ) : 0 );
      }

      /// The message libc's `abort()` fails the action with, in a contract and in the native tester.
      inline constexpr std::string_view abort_message = "abort() called";
   }


   /**
    * Return codes returned by host functions
    */
   enum return_code : int32_t {
      failure = -1,
      success = 0
   };

   /**
    *  @defgroup system System
    *  @ingroup core
    *  @brief Defines wrappers over sysio_assert_message and sysio_assert_code
    *
    *  The host functions abort unconditionally; `check` tests the predicate in the contract and makes the host call
    *  only when it fails. The chain keeps the first 1024 bytes of a message.
    */


   /**
    *  Assert if the predicate fails and use the supplied message.
    *
    *  @ingroup system
    *
    *  Example:
    *  @code
    *  sysio::check(a == b, "a does not equal b");
    *  @endcode
    */
   inline void check(bool pred, std::string_view msg) {
      if (!pred)
         internal_use_do_not_use::sysio_assert_message(msg.data(), msg.size());
   }

   /**
    *  Assert if the predicate fails and use callable to generate assertion message.
    *
    *  Allows for "lazily" generating an expensive message only when the predicate fails.
    *
    *  @ingroup system
    *
    *  Example:
    *  @code
    *  sysio::check(sysio::current_time_point() >= time, [&] {
    *     std::string err_msg = "Upgrade failed: Account '";
    *     err_msg += account.to_string();
    *     err_msg += "' disabled until ";
    *     err_msg += time.to_string();
    *     return err_msg;
    *  });
    *  @endcode
    */
   template<
      typename F,
      typename = std::enable_if_t<
         std::is_invocable_v<F> &&
         std::is_convertible_v<std::invoke_result_t<F>, std::string_view>
      >
   >
   inline void check(bool pred, F&& msg_generator) {
      if (!pred)
         check(pred, std::string_view(msg_generator()));
   }

   /**
    *  Assert if the predicate fails and use the supplied message.
    *
    *  @ingroup system
    *  @param pred - the predicate; the action aborts when it is false
    *  @param msg - a null-terminated message; its length is computed only when `pred` is false. A null `msg`
    *  aborts with an empty message.
    *
    *  Example:
    *  @code
    *  sysio::check(a == b, "a does not equal b");
    *  @endcode
    */
   inline void check(bool pred, const char* msg) {
      if (!pred) {
         internal_use_do_not_use::check_failed(msg);
      }
   }

    /**
    *  Assert if the predicate fails and use the supplied message.
    *
    *  @ingroup system
    *
    *  Example:
    *  @code
    *  sysio::check(a == b, "a does not equal b");
    *  @endcode
    */
   inline void check(bool pred, const std::string& msg) {
      if (!pred) {
         internal_use_do_not_use::sysio_assert_message(msg.data(), msg.size());
      }
   }

   /**
    *  Assert if the predicate fails and use the supplied message.
    *
    *  @ingroup system
    *
    *  Example:
    *  @code
    *  sysio::check(a == b, "a does not equal b");
    *  @endcode
    */
   inline void check(bool pred, std::string&& msg) {
      if (!pred) {
         internal_use_do_not_use::sysio_assert_message(msg.data(), msg.size());
      }
   }


   /**
    *  Assert if the predicate fails and use a subset of the supplied message.
    *
    *  @ingroup system
    *
    *  Example:
    *  @code
    *  const char* msg = "a does not equal b b does not equal a";
    *  sysio::check(a == b, "a does not equal b", 18);
    *  @endcode
    */
   inline void check(bool pred, const char* msg, size_t n) {
      if (!pred) {
         internal_use_do_not_use::sysio_assert_message(msg, n);
      }
   }

   /**
    *  Assert if the predicate fails and use a subset of the supplied message.
    *
    *  @ingroup system
    *
    *  Example:
    *  @code
    *  std::string msg = "a does not equal b b does not equal a";
    *  sysio::check(a == b, msg, 18);
    *  @endcode
    */
   inline void check(bool pred, const std::string& msg, size_t n) {
      if (!pred) {
         internal_use_do_not_use::sysio_assert_message(msg.data(), n);
      }
   }

    /**
    *  Assert if the predicate fails and use the supplied error code.
    *
    *  @ingroup system
    *
    *  Example:
    *  @code
    *  sysio::check(a == b, 13);
    *  @endcode
    */
   inline void check(bool pred, uint64_t code) {
      if (!pred) {
         internal_use_do_not_use::sysio_assert_code(code);
      }
   }
} // namespace sysio
