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
 * @addtogroup transaction_c Transaction API
 * @ingroup c_api
 * @brief Defines C API for sending transactions and inline actions
 *
 * @details Deferred transactions will not be processed until a future block.  They
 * can therefore have no effect on the success of failure of their parent
 * transaction so long as they appear well formed.  If any other condition
 * causes the parent transaction to be marked as failing, then the deferred
 * transaction will never be processed.
 *
 * Deferred transactions must adhere to the permissions available to the
 * parent transaction or, in the future, delegated to the contract account
 * for future use.
 *
 * An inline message allows one contract to send another contract a message
 * which is processed immediately after the current message's processing
 * ends such that the success or failure of the parent transaction is
 * dependent on the success of the message. If an inline message fails in
 * processing then the whole tree of transactions and actions rooted in the
 * block will me marked as failing and none of effects on the database will
 * persist.
 *
 * Inline actions and Deferred transactions must adhere to the permissions
 * available to the parent transaction or, in the future, delegated to the
 * contract account for future use.
 * @{
 */

/**
 * Access a copy of the currently executing transaction.
 *
 * A `size` of 0 copies nothing and queries the size; a `size` smaller than the packed transaction receives its
 * first `size` bytes.
 *
 * @brief Access a copy of the currently executing transaction.
 * @param buffer - a buffer to write the current packed transaction to
 * @param size - the size of the buffer, 0 to query the size
 * @return the bytes copied, `min(size, transaction size)`, or the full size of the packed transaction when `size` is 0
 */
__attribute__((sysio_wasm_import))
uint32_t read_transaction( char* buffer, uint32_t size );

/**
 * Retrieves the indicated action from the active transaction.
 *
 * A `size` of 0 copies nothing and queries the size; a `size` smaller than the packed action receives its
 * first `size` bytes.
 *
 * @brief Retrieves the indicated action from the active transaction.
 * @param index - the index of the requested action
 * @param buff - output buffer for the packed action
 * @param size - the size of `buff`, 0 to query the size
 * @return -1 if `index` is out of range, otherwise the full size of the packed action
 */
__attribute__((sysio_wasm_import))
int32_t get_action( uint32_t index, char* buff, uint32_t size );

#ifdef __cplusplus
}
#endif
///}@
