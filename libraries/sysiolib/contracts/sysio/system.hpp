/**
 *  @file
 *  @copyright defined in eos/LICENSE
 */
#pragma once
#include "../../core/sysio/time.hpp"
#include "../../core/sysio/check.hpp"
#include "../../core/sysio/fixed_bytes.hpp"
#include "../../core/sysio/name.hpp"

namespace sysio {
  namespace internal_use_do_not_use {
    extern "C" {
      __attribute__((sysio_wasm_import, noreturn))
      void sysio_exit( int32_t code );

      struct  __attribute__((aligned (16))) capi_checksum256 {
         uint8_t hash[32];
      };

      __attribute__((sysio_wasm_import))
      bool is_feature_activated( const capi_checksum256* feature_digest );

      __attribute__((sysio_wasm_import))
      uint64_t get_sender();
      
      __attribute__((sysio_wasm_import))
      uint32_t get_block_num();

      __attribute__((sysio_wasm_import))
      void get_chain_id( uint8_t* result );

       __attribute__((sysio_wasm_import))
       int64_t get_ram_usage( uint64_t account );
    }
  }

  /**
   *  @addtogroup system System
   *  @ingroup contracts
   *  @brief Defines time related functions and sysio_exit
   */

   /**
    *  This method will abort execution of wasm without failing the contract.
    *  This is used to bypass all cleanup / destructors that would normally be
    *  called.
    *
       <html><p><b>
       WARNING: this method will immediately abort execution of wasm code that is on
                the stack and would be executed as the method normally returned.
                Problems can occur with write-caches, RAII, reference counting
                when this method aborts execution of wasm code immediately.
       </b></p></html>
    *  @ingroup system
    *
    *  @param code - must be 0. Any other value fails the action. The chain gives the code no meaning.
    *    Example:
    *
    *      @code
    *      sysio_exit(0);
    *      @endcode
   */
   inline void sysio_exit( int32_t code ) {
     internal_use_do_not_use::sysio_exit(code);
   }

   /**
   *  Returns the time in microseconds from 1970 of the current block as a time_point
   *
   *  @ingroup system
   *  @return time in microseconds from 1970 of the current block as a time_point
   */
   time_point current_time_point();

   /**
   *  Returns the time in microseconds from 1970 of the current block as a block_timestamp
   *
   *  @ingroup system
   *  @return time in microseconds from 1970 of the current block as a block_timestamp
   */
   block_timestamp current_block_time();

   using block_num_t = uint32_t;

   /**
   *  Returns the current block number 
   *
   *  @ingroup system
   *  @return the current block number 
   */
   inline block_num_t current_block_number() {
      return internal_use_do_not_use::get_block_num();
   }

   /// Return the WIRE genesis chain ID used for transaction signing.
   inline checksum256 get_chain_id() {
      internal_use_do_not_use::capi_checksum256 result;
      internal_use_do_not_use::get_chain_id(result.hash);
      return checksum256{result.hash};
   }

   /**
    * Check if specified protocol feature has been activated
    *
    * @ingroup system
    * @param feature_digest - digest of the protocol feature
    * @return true if the specified protocol feature has been activated, false otherwise
    */
   inline bool is_feature_activated( const checksum256& feature_digest ) {
      auto feature_digest_data = feature_digest.extract_as_byte_array();
      return internal_use_do_not_use::is_feature_activated(
         reinterpret_cast<const internal_use_do_not_use::capi_checksum256*>( feature_digest_data.data() )
      );
   }

   /**
    * Return name of account that sent current inline action
    *
    * @ingroup system
    * @return name of account that sent the current inline action (empty name if not called from inline action)
    */
   inline name get_sender() {
      return name( internal_use_do_not_use::get_sender() );
   }

   /**
    * Get the ram usage of an account
    *
    * @param account - name of the account whose ram usage to get.
    * @return number of bytes currently used by the account.
   */
   inline int64_t get_ram_usage( name account ) {
      return internal_use_do_not_use::get_ram_usage( account.value );
   }
}
