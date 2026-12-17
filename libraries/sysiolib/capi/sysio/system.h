/**
 *  @file
 *  @copyright defined in eos/LICENSE
 */
#pragma once
#include "types.h"
#ifdef __cplusplus
extern "C" {
#endif

/**
 * @addtogroup system
 * @ingroup c_api
 * @brief Defines API for interacting with system level intrinsics
 * @{
 */

/**
 *  Aborts processing of this action and unwinds all pending changes. The call never returns.
 *
 *  The chain keeps the first 1024 bytes of the message.
 *
 *  Example:
 *
 *  @code
 *  static const char msg[] = "One is not equal to two.";
 *  if (1 != 2) sysio_assert_message(msg, sizeof(msg) - 1);
 *  @endcode
 *
 *  @param msg - a pointer to the start of the string explaining the reason for failure
 *  @param msg_len - length of the string, in bytes
 */
__attribute__((sysio_wasm_import, noreturn))
void  sysio_assert_message( const char* msg, uint32_t msg_len );

/**
 *  Aborts processing of this action and unwinds all pending changes, reporting an error code. The call never
 *  returns.
 *
 *  @brief Aborts processing of this action and unwinds all pending changes
 *  @param code - the error code. A code in the chain's reserved range (at or above `generic_system_error`) aborts
 *  with a restricted-error-code failure instead of carrying the code.
 */
__attribute__((sysio_wasm_import, noreturn))
void  sysio_assert_code( uint64_t code );

 /**
 *  This method will abort execution of wasm without failing the contract. This is used to bypass all cleanup / destructors that would normally be called.
 *
 *  @param code - must be 0. Any other value fails the action. The chain gives the code no meaning.
 *  Example:
 *
 *  @code
 *  sysio_exit(0);
 *  @endcode
 */
__attribute__((sysio_wasm_import, noreturn))
void sysio_exit( int32_t code );

/**
 *  Returns the time in microseconds from 1970 of the current block
 *
 *  @return time in microseconds from 1970 of the current block
 */
__attribute__((sysio_wasm_import))
uint64_t  current_time( void );

/**
 *  Returns the current block number
 *
 *  @return current block number 
 */
__attribute__((sysio_wasm_import))
uint32_t  get_block_num( void );

/**
 * Check if specified protocol feature has been activated
 *
 * @param feature_digest - the 32-byte digest of the protocol feature
 * @param feature_digest_len - size of `feature_digest`; any value other than 32 fails the action
 * @return true if the specified protocol feature has been activated, false otherwise
 */
__attribute__((sysio_wasm_import))
bool is_feature_activated( const char* feature_digest, uint32_t feature_digest_len );

/**
 * Return name of account that sent current inline action
 *
 * @return name of account that sent the current inline action (empty name if not called from inline action)
 */
__attribute__((sysio_wasm_import))
capi_name get_sender( void );

 /**
  * Get the ram usage of an account
  *
  * @param account - name of the account whose ram usage to get.
  * @return number of bytes currently used by the account.
 */
 __attribute__((sysio_wasm_import))
 int64_t get_ram_usage( capi_name account );

#ifdef __cplusplus
}
#endif
///@}
