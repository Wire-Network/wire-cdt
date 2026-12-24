#pragma once
#include "producer_schedule.hpp"
#include "system.hpp"
#include "../../core/sysio/crypto.hpp"
#include "../../core/sysio/name.hpp"
#include "../../core/sysio/serialize.hpp"
#include "../../core/sysio/check.hpp"

#include <cstring>

namespace sysio {

   namespace internal_use_do_not_use {
      extern "C" {
         __attribute__((sysio_wasm_import))
         bool is_privileged( uint64_t account );

         __attribute__((sysio_wasm_import))
         void get_resource_limits( uint64_t account, int64_t* ram_bytes, int64_t* net_weight, int64_t* cpu_weight );

         __attribute__((sysio_wasm_import))
         void set_resource_limits( uint64_t account, int64_t ram_bytes, int64_t net_weight, int64_t cpu_weight );

         __attribute__((sysio_wasm_import))
         void set_privileged( uint64_t account, bool is_priv );

         __attribute__((sysio_wasm_import))
         void set_parameters_packed( const char* packed_parameters, uint32_t packed_parameters_size );

         __attribute__((sysio_wasm_import))
         uint32_t get_parameters_packed( const char* packed_parameter_ids, uint32_t packed_parameter_ids_size,
                                         char* packed_parameters, uint32_t packed_parameters_size );

         __attribute__((sysio_wasm_import))
         void set_proposed_producers( const char* producer_data, uint32_t producer_data_size );

         __attribute__((sysio_wasm_import))
         void preactivate_feature( const char* feature_digest, uint32_t feature_digest_len );

         __attribute__((sysio_wasm_import))
         uint32_t get_wasm_parameters_packed( char* packed_parameters, uint32_t packed_parameters_size,
                                              uint32_t max_version );

         __attribute__((sysio_wasm_import))
         void set_wasm_parameters_packed( const char* packed_parameters, uint32_t packed_parameters_size );
      }
   }

  /**
   *  @defgroup privileged Privileged
   *  @ingroup contracts
   *  @brief Defines C++ Privileged API
   *
   *  The functions that change chain state need a privileged contract. `is_privileged`, `get_resource_limits`,
   *  `get_blockchain_parameters` and `get_wasm_parameters` only read, and any contract may call them.
   */

   /**
    *  The ids of the chain's configuration parameters, as `get_parameters_packed` and `set_parameters_packed` take
    *  them. Each value packs as the type of the `blockchain_parameters` member of the same name.
    *
    *  @ingroup privileged
    */
   enum class blockchain_parameter_id : uint32_t {
      max_block_net_usage          = 0,  ///< uint64_t
      target_block_net_usage_pct   = 1,  ///< uint32_t
      max_transaction_net_usage    = 2,  ///< uint32_t
      net_usage_leeway             = 3,  ///< uint32_t
      max_block_cpu_usage          = 4,  ///< uint32_t
      target_block_cpu_usage_pct   = 5,  ///< uint32_t
      max_transaction_cpu_usage    = 6,  ///< uint32_t
      min_transaction_cpu_usage    = 7,  ///< uint32_t
      max_transaction_lifetime     = 8,  ///< uint32_t
      max_inline_action_size       = 9,  ///< uint32_t
      max_inline_action_depth      = 10, ///< uint16_t
      max_authority_depth          = 11, ///< uint16_t
      max_action_return_value_size = 12, ///< uint32_t
      max_kv_key_size              = 13, ///< uint32_t
      max_kv_value_size            = 14, ///< uint32_t
      max_kv_secondary_key_size    = 15, ///< uint32_t
      notify_cpu_stipend           = 16, ///< uint32_t
      max_transaction_inline_bytes = 17  ///< uint32_t
   };

   /**
    *  Tunable blockchain configuration that can be changed via consensus
    *  @ingroup privileged
    */
   struct blockchain_parameters {

      /**
      * The maximum net usage in instructions for a block
      * @brief the maximum net usage in instructions for a block
      */
      uint64_t max_block_net_usage;

      /**
      * The target percent (1% == 100, 100%= 10,000) of maximum net usage; exceeding this triggers congestion handling
      * @brief The target percent (1% == 100, 100%= 10,000) of maximum net usage; exceeding this triggers congestion handling
      */
      uint32_t target_block_net_usage_pct;

      /**
      * The maximum objectively measured net usage that the chain will allow regardless of account limits
      * @brief The maximum objectively measured net usage that the chain will allow regardless of account limits
      */
      uint32_t max_transaction_net_usage;

      /**
       * The amount of net usage leeway available whilst executing a transaction (still checks against new limits without leeway at the end of the transaction)
       * @brief The amount of net usage leeway available whilst executing a transaction  (still checks against new limits without leeway at the end of the transaction)
       */
      uint32_t net_usage_leeway;

      /**
      * The maximum billable cpu usage (in microseconds) for a block
      * @brief The maximum billable cpu usage (in microseconds) for a block
      */
      uint32_t max_block_cpu_usage;

      /**
      * The target percent (1% == 100, 100%= 10,000) of maximum cpu usage; exceeding this triggers congestion handling
      * @brief The target percent (1% == 100, 100%= 10,000) of maximum cpu usage; exceeding this triggers congestion handling
      */
      uint32_t target_block_cpu_usage_pct;

      /**
      * The maximum billable cpu usage (in microseconds) that the chain will allow regardless of account limits
      * @brief The maximum billable cpu usage (in microseconds) that the chain will allow regardless of account limits
      */
      uint32_t max_transaction_cpu_usage;

      /**
      * The minimum billable cpu usage (in microseconds) that the chain requires
      * @brief The minimum billable cpu usage (in microseconds) that the chain requires
      */
      uint32_t min_transaction_cpu_usage;

      /**
       * Maximum lifetime of a transacton
       * @brief Maximum lifetime of a transacton
       */
      uint32_t max_transaction_lifetime;

      /**
       * Maximum size of inline action
       * @brief Maximum size of inline action
       */
      uint32_t max_inline_action_size;

      /**
       * Maximum depth of inline action
       * @brief Maximum depth of inline action
       */
      uint16_t max_inline_action_depth;

      /**
       * Maximum authority depth
       * @brief Maximum authority depth
       */
      uint16_t max_authority_depth;

      /**
       * Maximum size of action return value
       */
      uint32_t max_action_return_value_size;

      /**
       * Maximum KV primary key size in bytes
       */
      uint32_t max_kv_key_size;

      /**
       * Maximum KV value size in bytes
       */
      uint32_t max_kv_value_size;

      /**
       * Maximum KV secondary key size in bytes
       */
      uint32_t max_kv_secondary_key_size;

      /**
       * CPU (in microseconds) of a notified contract's code that whoever pays for the notifying action covers; the
       * contract pays only for its CPU past it. 0 means no stipend.
       */
      uint32_t notify_cpu_stipend;

      /**
       * Most bytes the inline actions and notifications of one transaction may carry together, each counted as its
       * packed action.
       */
      uint32_t max_transaction_inline_bytes;


      SYSLIB_SERIALIZE( blockchain_parameters,
                        (max_block_net_usage)(target_block_net_usage_pct)
                        (max_transaction_net_usage)(net_usage_leeway)

                        (max_block_cpu_usage)(target_block_cpu_usage_pct)
                        (max_transaction_cpu_usage)(min_transaction_cpu_usage)

                        (max_transaction_lifetime)
                        (max_inline_action_size)(max_inline_action_depth)(max_authority_depth)

                        (max_action_return_value_size)
                        (max_kv_key_size)(max_kv_value_size)(max_kv_secondary_key_size)
                        (notify_cpu_stipend)(max_transaction_inline_bytes)
      )
   };

   /**
    *  Set the blockchain parameters: every `blockchain_parameter_id`, through `set_parameters_packed`
    *
    *  @ingroup privileged
    *  @param params - New blockchain parameters to set
    */
   void set_blockchain_parameters(const sysio::blockchain_parameters& params);

   /**
    *  Retrieve the blockchain parameters: every `blockchain_parameter_id`, through `get_parameters_packed`
    *
    *  Fails the action if the chain's reply is not exactly one value for each id.
    *
    *  @ingroup privileged
    *  @param params - It will be replaced with the retrieved blockchain params
    */
   void get_blockchain_parameters(sysio::blockchain_parameters& params);

   /**
    *  The limits on contract WebAssembly modules, as `get_wasm_parameters_packed` and `set_wasm_parameters_packed`
    *  pack them after their version
    *
    *  @ingroup privileged
    */
   struct wasm_parameters {
      uint32_t max_mutable_global_bytes; ///< bytes of mutable globals: 4 for an i32 or f32, 8 for an i64 or f64
      uint32_t max_table_elements;       ///< elements of a table
      uint32_t max_section_elements;     ///< elements of each section
      uint32_t max_linear_memory_init;   ///< bytes of memory data segments may initialize, from address 0
      uint32_t max_func_local_bytes;     ///< bytes of a function's parameters and locals
      uint32_t max_nested_structures;    ///< nesting depth of structured control instructions, the function included
      uint32_t max_symbol_bytes;         ///< bytes of an import or export name
      uint32_t max_module_bytes;         ///< bytes of a module
      uint32_t max_code_bytes;           ///< bytes of a function body
      uint32_t max_pages;                ///< 64 KiB pages of linear memory
      uint32_t max_call_depth;           ///< functions on the stack

      SYSLIB_SERIALIZE( wasm_parameters, (max_mutable_global_bytes)(max_table_elements)(max_section_elements)
                        (max_linear_memory_init)(max_func_local_bytes)(max_nested_structures)(max_symbol_bytes)
                        (max_module_bytes)(max_code_bytes)(max_pages)(max_call_depth) )
   };

   namespace privileged_detail {
      /// The version `get_wasm_parameters_packed` and `set_wasm_parameters_packed` pack before the limits.
      inline constexpr uint32_t wasm_parameters_version = 0;

      /// The packed size: the version, then the limits.
      inline constexpr uint32_t packed_wasm_parameters_size = sizeof( uint32_t ) + sizeof( wasm_parameters );

      static_assert( sizeof( wasm_parameters ) == 11 * sizeof( uint32_t ), "wasm_parameters packs as its bytes" );
   }

   /**
    *  Set the limits on contract WebAssembly modules, through `set_wasm_parameters_packed`
    *
    *  @ingroup privileged
    *  @param params - the new limits
    */
   inline void set_wasm_parameters( const wasm_parameters& params ) {
      char packed[privileged_detail::packed_wasm_parameters_size];
      std::memcpy( packed, &privileged_detail::wasm_parameters_version, sizeof( uint32_t ) );
      std::memcpy( packed + sizeof( uint32_t ), &params, sizeof( params ) );
      internal_use_do_not_use::set_wasm_parameters_packed( packed, sizeof( packed ) );
   }

   /**
    *  Retrieve the limits on contract WebAssembly modules, through `get_wasm_parameters_packed`
    *
    *  Fails the action if the chain's reply is not version 0 of the limits.
    *
    *  @ingroup privileged
    *  @return the current limits
    */
   inline wasm_parameters get_wasm_parameters() {
      char packed[privileged_detail::packed_wasm_parameters_size];
      const uint32_t size = internal_use_do_not_use::get_wasm_parameters_packed(
         packed, sizeof( packed ), privileged_detail::wasm_parameters_version );
      uint32_t version = 0;
      std::memcpy( &version, packed, sizeof( version ) );
      sysio::check( size == sizeof( packed ) && version == privileged_detail::wasm_parameters_version,
                    "get_wasm_parameters: unexpected reply" );
      wasm_parameters params;
      std::memcpy( &params, packed + sizeof( uint32_t ), sizeof( params ) );
      return params;
   }

    /**
    *  Get the resource limits of an account
    *
    *  @ingroup privileged
    *  @param account - name of the account whose resource limit to get
    *  @param ram_bytes -  output to hold retrieved ram limit in absolute bytes
    *  @param net_weight - output to hold net limit
    *  @param cpu_weight - output to hold cpu limit
    */
   inline void get_resource_limits( name account, int64_t& ram_bytes, int64_t& net_weight, int64_t& cpu_weight ) {
      internal_use_do_not_use::get_resource_limits( account.value, &ram_bytes, &net_weight, &cpu_weight );
   }

   /**
    *  Set the resource limits of an account
    *
    *  @ingroup privileged
    *  @param account - name of the account whose resource limit to be set
    *  @param ram_bytes - ram limit in absolute bytes
    *  @param net_weight - fractionally proportionate net limit of available resources based on (weight / total_weight_of_all_accounts)
    *  @param cpu_weight - fractionally proportionate cpu limit of available resources based on (weight / total_weight_of_all_accounts)
    */
   inline void set_resource_limits( name account, int64_t ram_bytes, int64_t net_weight, int64_t cpu_weight ) {
      internal_use_do_not_use::set_resource_limits( account.value, ram_bytes, net_weight, cpu_weight );
   }

   /**
    *  Proposes a schedule change
    *
    *  @ingroup privileged
    *  @note Once the block that contains the proposal becomes irreversible, the schedule is promoted to "pending" automatically. Once the block that promotes the schedule is irreversible, the schedule will become "active"
    *  @param prods - vector of producer authorities. An invalid schedule fails the action.
    */
   inline void set_proposed_producers( const std::vector<producer_authority>& prods ) {
      const auto packed_prods = sysio::pack( prods );
      internal_use_do_not_use::set_proposed_producers( packed_prods.data(), packed_prods.size() );
   }

   /**
    *  Check if an account is privileged
    *
    *  @ingroup privileged
    *  @param account - name of the account to be checked
    *  @return true if the account is privileged
    *  @return false if the account is not privileged
    */
   inline bool is_privileged( name account ) {
      return internal_use_do_not_use::is_privileged( account.value );
   }

   /**
    *  Set the privileged status of an account
    *
    *  @ingroup privileged
    *  @param account - name of the account whose privileged account to be set
    *  @param is_priv - privileged status
    */
   inline void set_privileged( name account, bool is_priv ) {
      internal_use_do_not_use::set_privileged( account.value, is_priv );
   }

   /**
    * Pre-activate protocol feature
    *
    * @ingroup privileged
    * @param feature_digest - digest of the protocol feature to pre-activate
    */
   inline void preactivate_feature( const checksum256& feature_digest ) {
      const auto feature_digest_data = feature_digest.extract_as_byte_array();
      internal_use_do_not_use::preactivate_feature( reinterpret_cast<const char*>( feature_digest_data.data() ),
                                                    feature_digest_data.size() );
   }

}
