#pragma once
#include "types.h"
#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup privileged_c Privileged C API
 * @ingroup c_api
 * @brief Defines %C Privileged API
 *
 * The functions that change chain state need a privileged contract. `is_privileged`, `get_resource_limits`,
 * `get_parameters_packed` and `get_wasm_parameters_packed` only read, and any contract may call them.
 */

 /**
 * Get the resource limits of an account
 *
 * @param account - name of the account whose resource limit to get
 * @param ram_bytes - pointer to `int64_t` to hold retrieved ram limit in absolute bytes
 * @param net_weight - pointer to `int64_t` to hold net limit
 * @param cpu_weight - pointer to `int64_t` to hold cpu limit
 * @pre the three outputs do not overlap; overlapping outputs fail the action
 */
__attribute__((sysio_wasm_import))
void get_resource_limits( capi_name account, int64_t* ram_bytes, int64_t* net_weight, int64_t* cpu_weight );

/**
 * Set the resource limits of an account
 *
 * @param account - name of the account whose resource limit to be set
 * @param ram_bytes - ram limit in absolute bytes
 * @param net_weight - fractionally proportionate net limit of available resources based on (weight / total_weight_of_all_accounts)
 * @param cpu_weight - fractionally proportionate cpu limit of available resources based on (weight / total_weight_of_all_accounts)
 */
__attribute__((sysio_wasm_import))
void set_resource_limits( capi_name account, int64_t ram_bytes, int64_t net_weight, int64_t cpu_weight );

/**
 * Proposes a schedule change
 *
 * @note Once the block that contains the proposal becomes irreversible, the schedule is promoted to "pending" automatically. Once the block that promotes the schedule is irreversible, the schedule will become "active"
 * @param producer_data - a packed `vector<producer_authority>` in the appropriate producer schedule order. Trailing
 *    bytes and an invalid schedule fail the action.
 * @param producer_data_size - size of the data buffer
 */
__attribute__((sysio_wasm_import))
void set_proposed_producers( const char* producer_data, uint32_t producer_data_size );

/**
 * Check if an account is privileged
 *
 * @param account - name of the account to be checked
 * @return true if the account is privileged
 * @return false if the account is not privileged
 */
__attribute__((sysio_wasm_import))
bool is_privileged( capi_name account );

/**
 * Set the privileged status of an account
 *
 * @param account - name of the account whose privileged account to be set
 * @param is_priv - privileged status
 */
__attribute__((sysio_wasm_import))
void set_privileged( capi_name account, bool is_priv );

/**
 * Set blockchain parameters by id
 *
 * `packed_parameters` is `varuint32 count`, then `count` pairs of `varuint32 id` and the parameter's value packed
 * as its own type. An unknown or duplicate id, or trailing bytes, fail the action.
 *
 * @param packed_parameters - the packed id/value pairs
 * @param packed_parameters_size - size of `packed_parameters`, in bytes
 */
__attribute__((sysio_wasm_import))
void set_parameters_packed( const char* packed_parameters, uint32_t packed_parameters_size );

/**
 * Retrieve blockchain parameters by id
 *
 * `packed_parameter_ids` is `varuint32 count`, then `count` `varuint32` ids. The output has the
 * `set_parameters_packed` layout, one entry per requested id. An unknown or duplicate id fails the action, also when
 * only the size is queried. A `packed_parameters_size` of 0 copies nothing and queries the size; a short buffer
 * receives the prefix.
 *
 * @param packed_parameter_ids - the packed ids to read. Trailing bytes fail the action.
 * @param packed_parameter_ids_size - size of `packed_parameter_ids`, in bytes
 * @param packed_parameters - output buffer for the packed id/value pairs
 * @param packed_parameters_size - size of `packed_parameters`, in bytes; 0 to query the size
 * @return the full size of the packed id/value pairs, whatever `packed_parameters_size` is
 */
__attribute__((sysio_wasm_import))
uint32_t get_parameters_packed( const char* packed_parameter_ids, uint32_t packed_parameter_ids_size,
                                char* packed_parameters, uint32_t packed_parameters_size );

/**
 * Retrieve the limits on contract WebAssembly modules
 *
 * The output is a `uint32_t` version, 0, then the eleven `uint32_t` limits in the order of `sysio::wasm_parameters`,
 * little-endian: 48 bytes. A `packed_parameters_size` of 0 copies nothing and queries the size; a short buffer receives
 * the prefix.
 *
 * @param packed_parameters - output buffer for the packed parameters
 * @param packed_parameters_size - size of `packed_parameters`, in bytes; 0 to query the size
 * @param max_version - the highest version the caller reads; any value other than 0 fails the action
 * @return the full size of the packed parameters
 */
__attribute__((sysio_wasm_import))
uint32_t get_wasm_parameters_packed( char* packed_parameters, uint32_t packed_parameters_size, uint32_t max_version );

/**
 * Set the limits on contract WebAssembly modules
 *
 * @param packed_parameters - the parameters in the `get_wasm_parameters_packed` layout. Trailing bytes, an unknown
 *        version, or limits the chain refuses fail the action.
 * @param packed_parameters_size - size of `packed_parameters`, in bytes
 */
__attribute__((sysio_wasm_import))
void set_wasm_parameters_packed( const char* packed_parameters, uint32_t packed_parameters_size );

/**
 * Pre-activate protocol feature
 *
 * @param feature_digest - the 32-byte digest of the protocol feature to pre-activate
 * @param feature_digest_len - size of `feature_digest`; any value other than 32 fails the action
 */
__attribute__((sysio_wasm_import))
void preactivate_feature( const char* feature_digest, uint32_t feature_digest_len );

#ifdef __cplusplus
}
#endif
