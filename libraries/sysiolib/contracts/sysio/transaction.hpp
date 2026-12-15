/**
 *  @file
 *  @copyright defined in eos/LICENSE
 */
#pragma once
#include "action.hpp"
#include "system.hpp"
#include "../../core/sysio/time.hpp"
#include "../../core/sysio/serialize.hpp"

#include <vector>

namespace sysio {
   namespace internal_use_do_not_use {
      extern "C" {
         __attribute__((sysio_wasm_import))
         uint32_t read_transaction( char* buffer, uint32_t size );

         __attribute__((sysio_wasm_import))
         int32_t get_action( uint32_t index, char* buffer, uint32_t size );
      }
   }

  /**
   *  @defgroup transaction Transaction
   *  @ingroup contracts
   *  @brief Type-safe C++ wrappers for transaction C API
   *
   *  @details An inline message allows one contract to send another contract a message
   *  which is processed immediately after the current message's processing
   *  ends such that the success or failure of the parent transaction is
   *  dependent on the success of the message. If an inline message fails in
   *  processing then the whole tree of transactions and actions rooted in the
   *  block will me marked as failing and none of effects on the database will
   *  persist.
   *
   *  Inline actions and Deferred transactions must adhere to the permissions
   *  available to the parent transaction or, in the future, delegated to the
   *  contract account for future use.
   *
   *  @note There are some methods from the @ref transactioncapi that can be used directly from C++
   */

  /**
   *  @ingroup transaction
   */
   typedef std::tuple<uint16_t, std::vector<char>> extension;

   /**
    *  @ingroup transaction
    */
   typedef std::vector<extension> extensions_type;

   /**
    *  Class transaction_header contains details about the transaction
    *
    *  @ingroup transaction
    *  @brief Contains details about the transaction
    */

   class transaction_header {
   public:

      /**
       * Construct a new transaction_header with an expiration of now + 60 seconds.
       *
       * @brief Construct a new transaction_header object initialising the transaction header expiration to now + 60 seconds
       */
      transaction_header( time_point_sec exp = time_point_sec(current_time_point()) + 60)
         :expiration(exp)
      {}

      time_point_sec  expiration;
      uint16_t        ref_block_num;
      uint32_t        ref_block_prefix;
      unsigned_int    max_net_usage_words = 0UL; /// number of 8 byte words this transaction can serialize into after compressions
      uint8_t         max_cpu_usage_ms = 0UL; /// number of CPU usage units to bill transaction for
      unsigned_int    delay_sec = 0UL; /// number of seconds to delay transaction, default: 0

      SYSLIB_SERIALIZE( transaction_header, (expiration)(ref_block_num)(ref_block_prefix)(max_net_usage_words)(max_cpu_usage_ms)(delay_sec) )
   };

   /**
    *  Class transaction contains the actions, context_free_actions and extensions type for a transaction
    *
    *  @ingroup transaction
    *  @details The chain does not support context-free actions: it rejects a transaction whose
    *  `context_free_actions` is not empty. The field stays so that a transaction packs as the chain expects.
    */
   class transaction : public transaction_header {
   public:

      /**
       * Construct a new transaction with an expiration of now + 60 seconds.
       */
      transaction(time_point_sec exp = time_point_sec(current_time_point()) + 60) : transaction_header( exp ) {}

      std::vector<action>  context_free_actions;
      std::vector<action>  actions;
      extensions_type      transaction_extensions;

      SYSLIB_SERIALIZE_DERIVED( transaction, transaction_header, (context_free_actions)(actions)(transaction_extensions) )
   };

   /**
    *  Retrieve the indicated action from the active transaction.
    *
    *  @ingroup transaction
    *  @param index - the index of the requested action; an index out of range fails the action
    *  @return the indicated action
    */
   inline action get_action( uint32_t index ) {
      constexpr size_t max_stack_buffer_size = 512;
      const int32_t s = internal_use_do_not_use::get_action( index, nullptr, 0 );
      sysio::check( s > 0, "get_action: action index out of range" );
      const size_t size = static_cast<size_t>(s);
      const bool on_heap = max_stack_buffer_size < size;
      char* buffer = static_cast<char*>( on_heap ? malloc(size) : alloca(size) );
      sysio::check( buffer != nullptr, "get_action: buffer allocation failed" );
      const int32_t size2 = internal_use_do_not_use::get_action( index, buffer, size );
      sysio::check( size2 >= 0 && size == static_cast<size_t>(size2), "get_action: inconsistent action size" );
      action act = sysio::unpack<sysio::action>( buffer, size );
      if ( on_heap )
         free( buffer );
      return act;
   }

   /**
    *  Access a copy of the currently executing transaction.
    *
    *  A `sz` of 0 queries the size; a `sz` smaller than the packed transaction receives its first `sz` bytes.
    *
    *  @ingroup transaction
    *  @param ptr - buffer for the packed transaction
    *  @param sz - size of `ptr`, in bytes
    *  @return the bytes copied, `min(sz, transaction size)`, or the full size of the packed transaction when `sz` is 0
    */
   inline uint32_t read_transaction( char* ptr, uint32_t sz ) {
      return internal_use_do_not_use::read_transaction( ptr, sz );
   }
}
