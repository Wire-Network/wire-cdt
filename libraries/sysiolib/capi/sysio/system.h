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
 *  Aborts processing of this action and unwinds all pending changes if the test condition is true
 *
 *  @param test - false to abort, true to ignore. It is a bool, so a non-zero value such as `flags & 8` converts to true.
 *
 *  Example:
 *
 *  @code
 *  sysio_assert(1 == 2, "One is not equal to two.");
 *  sysio_assert(1 == 1, "One is not equal to one.");
 *  @endcode
 *
 *  @param msg - a null terminated string explaining the reason for failure
 */
__attribute__((sysio_wasm_import))
void  sysio_assert( bool test, const char* msg );

/**
 *  Aborts processing of this action and unwinds all pending changes if the test condition is true
 *
 *  @param test - false to abort, true to ignore. It is a bool, so a non-zero value such as `flags & 8` converts to true.
 *  @param msg - a pointer to the start of string explaining the reason for failure
 *  @param msg_len - length of the string
 */
__attribute__((sysio_wasm_import))
void  sysio_assert_message( bool test, const char* msg, uint32_t msg_len );

/**
 *  Aborts processing of this action and unwinds all pending changes if the test condition is true
 *
 *  @brief Aborts processing of this action and unwinds all pending changes
 *  @param test - false to abort, true to ignore. It is a bool, so a non-zero value such as `flags & 8` converts to true.
 *  @param code - the error code
 */
__attribute__((sysio_wasm_import))
void  sysio_assert_code( bool test, uint64_t code );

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

/** Write the chain's genesis ID as 32 bytes in canonical order to result. */
__attribute__((sysio_wasm_import))
void get_chain_id( uint8_t* result );

/**
 * Check if specified protocol feature has been activated
 *
 * @param feature_digest - digest of the protocol feature
 * @return true if the specified protocol feature has been activated, false otherwise
 */
__attribute__((sysio_wasm_import))
bool is_feature_activated( const struct capi_checksum256* feature_digest );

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
