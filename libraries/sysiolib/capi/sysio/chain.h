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
 *  @addtogroup chain
 *  @ingroup c_api
 *  @brief Defines %C API for querying internal chain state
 *  @{
 */

 /**
  *  Gets the set of active producers.
  *
  *  @param producers - Pointer to a buffer of account names; a short buffer receives the first `datalen` bytes
  *  @param datalen - Byte length of buffer; 0 copies nothing and queries the size
  *
  *  @return uint32_t - The bytes copied, `min(datalen, list size)`, or the full size of the active producer list in
  *  bytes when `datalen` is 0
  *  @pre `producers` is a pointer to a range of memory at least `datalen` bytes long
  *  @post the passed in `producers` pointer gets the array of active producers.
  *
  *  Example:
  *
  *  @code
  *  capi_name producers[21];
  *  uint32_t copied = get_active_producers(producers, sizeof(capi_name)*21); // the bytes copied
  *  @endcode
  */
__attribute__((sysio_wasm_import))
uint32_t get_active_producers( capi_name* producers, uint32_t datalen );

#ifdef __cplusplus
}
#endif
/// @}
