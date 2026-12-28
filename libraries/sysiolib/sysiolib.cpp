#include "core/sysio/datastream.hpp"
#include "core/sysio/powers.hpp"
#include "core/sysio/print.hpp"
#include "contracts/sysio/system.hpp"
#include "contracts/sysio/privileged.hpp"

#include <algorithm>
#include <string_view>
#include <type_traits>

extern "C" volatile uint64_t sysio_contract_name = 0;
extern "C" void sysio_set_contract_name(uint64_t n) { sysio_contract_name = n; } // LLVM creates the call to this at the beginning of apply

namespace {
   /// Calls `f(id, member)` for every chain configuration parameter, in id order. One table for both directions of
   /// set_blockchain_parameters / get_blockchain_parameters.
   template <typename Params, typename F>
   constexpr void for_each_blockchain_parameter( Params& p, F&& f ) {
      using id = sysio::blockchain_parameter_id;
      f( id::max_block_net_usage,          p.max_block_net_usage );
      f( id::target_block_net_usage_pct,   p.target_block_net_usage_pct );
      f( id::max_transaction_net_usage,    p.max_transaction_net_usage );
      f( id::net_usage_leeway,             p.net_usage_leeway );
      f( id::max_block_cpu_usage,          p.max_block_cpu_usage );
      f( id::target_block_cpu_usage_pct,   p.target_block_cpu_usage_pct );
      f( id::max_transaction_cpu_usage,    p.max_transaction_cpu_usage );
      f( id::min_transaction_cpu_usage,    p.min_transaction_cpu_usage );
      f( id::max_transaction_lifetime,     p.max_transaction_lifetime );
      f( id::max_inline_action_size,       p.max_inline_action_size );
      f( id::max_inline_action_depth,      p.max_inline_action_depth );
      f( id::max_authority_depth,          p.max_authority_depth );
      f( id::max_action_return_value_size, p.max_action_return_value_size );
      f( id::max_kv_key_size,              p.max_kv_key_size );
      f( id::max_kv_value_size,            p.max_kv_value_size );
      f( id::max_kv_secondary_key_size,    p.max_kv_secondary_key_size );
      f( id::notify_cpu_stipend,           p.notify_cpu_stipend );
      f( id::max_transaction_inline_bytes, p.max_transaction_inline_bytes );
   }

   /// The wire value of a parameter id. `magic_enum` is not on the CDT libraries' include path.
   constexpr uint32_t to_wire_id( sysio::blockchain_parameter_id id ) {
      return static_cast<std::underlying_type_t<sysio::blockchain_parameter_id>>( id );
   }

   /// Number of chain configuration parameters.
   constexpr uint32_t blockchain_parameter_count() {
      uint32_t count = 0;
      const sysio::blockchain_parameters params{};
      for_each_blockchain_parameter( params, [&]( sysio::blockchain_parameter_id, const auto& ) { ++count; } );
      return count;
   }

   /// Packed size of every parameter's id and value, after the count: what get_parameters_packed returns for all
   /// of them and set_parameters_packed takes.
   constexpr size_t packed_blockchain_parameters_size() {
      size_t size = sysio::detail::varint::unsigned_int_size( blockchain_parameter_count() );
      const sysio::blockchain_parameters params{};
      for_each_blockchain_parameter( params, [&]( sysio::blockchain_parameter_id id, const auto& value ) {
         size += sysio::detail::varint::unsigned_int_size( to_wire_id( id ) ) + sizeof( value );
      } );
      return size;
   }

   /// Packed size of every parameter's id, after the count: the get_parameters_packed request for all of them.
   constexpr size_t packed_blockchain_parameter_ids_size() {
      size_t size = sysio::detail::varint::unsigned_int_size( blockchain_parameter_count() );
      const sysio::blockchain_parameters params{};
      for_each_blockchain_parameter( params, [&]( sysio::blockchain_parameter_id id, const auto& ) {
         size += sysio::detail::varint::unsigned_int_size( to_wire_id( id ) );
      } );
      return size;
   }
}

#ifndef SYSIO_NATIVE
/// libc's abort(), for libc and libc++ code compiled into a contract: there is no host abort, so it fails the action
/// with a message. (The native tester defines its own, and native contract modules get theirs from
/// native_abort.hpp.)
extern "C" __attribute__((noreturn)) void abort() {
   using sysio::internal_use_do_not_use::abort_message;
   sysio::internal_use_do_not_use::sysio_assert_message( abort_message.data(), abort_message.size() );
}
#endif

// The two hooks below keep the vendored cdt-musl and cdt-libcxx unchanged. Each calls a name that used to be a host
// function and no longer is; defining it here resolves the call inside the contract, so no import is left. Neither
// is part of the contract-facing API.

/// The console output hook of cdt-musl's stdio: printf's _putchar and __stdio_write call it with each chunk of
/// output. The chunk prints whole.
extern "C" void prints_l( const char* text, size_t size ) {
   sysio::printl( text, size );
}

/// The assert hook of cdt-libcxx: its __cxa_pure_virtual calls sysio_assert(false, "pure virtual method called").
extern "C" void sysio_assert( unsigned int test, const char* msg ) {
   sysio::check( test != 0, msg );
}

namespace sysio {
   extern "C" {
      __attribute__((sysio_wasm_import))
      uint64_t current_time();
     __attribute__((sysio_wasm_import))
     uint32_t get_active_producers(uint64_t*, uint32_t);
   }

   // producer_schedule.hpp
   bool block_signing_authority_v0::is_valid()const {
      if( keys.size() > max_keys )
         return false; // more keys than the chain takes

      uint32_t sum_weights = 0;
      std::set<sysio::public_key> unique_keys;

      for (const auto& kw: keys ) {
         if( std::numeric_limits<uint32_t>::max() - sum_weights <= kw.weight ) {
            sum_weights = std::numeric_limits<uint32_t>::max();
         } else {
            sum_weights += kw.weight;
         }

         unique_keys.insert(kw.key);
      }

      if( keys.size() != unique_keys.size() )
         return false; // producer authority includes a duplicated key

      if( threshold == 0 )
         return false; // producer authority has a threshold of 0

      if( sum_weights < threshold )
         return false; // producer authority is unsatisfiable

      return true;
   }

   // privileged.hpp
   void set_blockchain_parameters(const sysio::blockchain_parameters& params) {
      char buf[packed_blockchain_parameters_size()];
      sysio::datastream<char*> ds( buf, sizeof(buf) );
      ds << sysio::unsigned_int( blockchain_parameter_count() );
      for_each_blockchain_parameter( params, [&]( sysio::blockchain_parameter_id id, const auto& value ) {
         ds << sysio::unsigned_int( to_wire_id( id ) ) << value;
      } );
      internal_use_do_not_use::set_parameters_packed( buf, ds.tellp() );
   }

   void get_blockchain_parameters(sysio::blockchain_parameters& params) {
      char ids[packed_blockchain_parameter_ids_size()];
      sysio::datastream<char*> ids_ds( ids, sizeof(ids) );
      ids_ds << sysio::unsigned_int( blockchain_parameter_count() );
      for_each_blockchain_parameter( params, [&]( sysio::blockchain_parameter_id id, const auto& ) {
         ids_ds << sysio::unsigned_int( to_wire_id( id ) );
      } );

      char buf[packed_blockchain_parameters_size()];
      const uint32_t size = internal_use_do_not_use::get_parameters_packed( ids, ids_ds.tellp(), buf, sizeof(buf) );
      sysio::check( size == sizeof(buf), "get_blockchain_parameters: unexpected size of the packed parameters" );

      sysio::datastream<const char*> ds( buf, size );
      sysio::unsigned_int count;
      ds >> count;
      sysio::check( count.value == blockchain_parameter_count(),
                    "get_blockchain_parameters: unexpected number of packed parameters" );
      // One bit per id: every id must arrive exactly once, or a member would be left unread.
      static_assert( blockchain_parameter_count() <= sizeof(uint32_t) * 8 );
      uint32_t seen = 0;
      for ( uint32_t i = 0; i < count.value; ++i ) {
         sysio::unsigned_int wire_id;
         ds >> wire_id;
         bool known = false;
         for_each_blockchain_parameter( params, [&]( sysio::blockchain_parameter_id id, auto& value ) {
            if ( to_wire_id( id ) == wire_id.value ) {
               const uint32_t bit = uint32_t{1} << to_wire_id( id );
               sysio::check( ( seen & bit ) == 0, "get_blockchain_parameters: duplicate parameter id" );
               seen |= bit;
               ds >> value;
               known = true;
            }
         } );
         sysio::check( known, "get_blockchain_parameters: unknown parameter id" );
      }
      sysio::check( ds.remaining() == 0, "get_blockchain_parameters: trailing bytes after the packed parameters" );
   }

   // system.hpp
   // NOTE: No `static` caching here. In WASM each action execution gets a fresh
   // module instance so static would be harmless, but for native-module builds
   // the .so persists across calls and a cached value would be stale.
   time_point current_time_point() {
      return time_point(microseconds(static_cast<int64_t>(current_time())));
   }

   block_timestamp current_block_time() {
      return block_timestamp(current_time_point());
   }

   std::vector<name> get_active_producers() {
      const auto buffer_size = get_active_producers(nullptr, 0);
      const auto prod_cnt = buffer_size / sizeof(name);
      std::vector<name> active_prods(prod_cnt);
      get_active_producers((uint64_t*)active_prods.data(), buffer_size);
      return active_prods;
   }

   // powers.hpp
   template const std::array<uint64_t, 20>  powers_of_base<10, uint64_t>;

   /**
    *  Writes a number as a string to the provided char buffer
    *
    *  @brief Writes number x 10^(-num_decimal_places) (optionally negative) as a string to the provided char buffer
    *  @pre The range [begin, end) must be a valid range of memory to write to.
    *  @param begin - The start of the char buffer
    *  @param end - Just past the end of the char buffer
    *  @param dry_run - If true, do not actually write anything into the range.
    *  @param number - The number to print before shifting the decimal point to the left by num_decimal_places.
    *  @param num_decimal_places - The number of decimal places to shift the decimal point.
    *  @param negative - Whether to print a minus sign in the front.
    *  @return char* - Just past the end of the last character that would be written assuming dry_run == false and end was large enough to provide sufficient space. (Meaning only applies if returned pointer >= begin.)
    *  @post If the output string fits within the range [begin, end), the range [begin, returned pointer) contains the string representation of the number. Nothing is written if dry_run == true or returned pointer > end (insufficient space) or if returned pointer < begin (overflow in calculating desired end).
    */
   char* write_decimal( char* begin, char* end, bool dry_run, uint64_t number, uint8_t num_decimal_places, bool negative ) {
      const auto& powers_of_ten = powers_of_base<10, uint64_t>;

      uint8_t num_digits = (std::upper_bound( powers_of_ten.begin(), powers_of_ten.end(), number ) - powers_of_ten.begin()); // num_digits == 0 iff number == 0
      // 0 <= num_digits <= 20

      uint16_t characters_needed = std::max( num_digits, num_decimal_places );
      uint16_t decimal_point_pos = num_digits;
      if( num_decimal_places >= num_digits ) {
         ++characters_needed; // space needing for additional leading zero digit
         decimal_point_pos = 1;
      } else {
         decimal_point_pos -= num_decimal_places;
      }
      if( num_decimal_places > 0 ) ++characters_needed; // space for decimal point
      uint16_t after_minus_pos = 0;
      if( negative ) {
         ++characters_needed; // space for minus sign
         ++after_minus_pos;
         ++decimal_point_pos;
      }
      // 1 <= characters_needed <= 258
      // 1 <= decimal_point_pos <= num_digits + 1 <= 21

      char* actual_end = begin + characters_needed;
      if( dry_run || (actual_end < begin) || (actual_end > end) ) return actual_end;

      int i = characters_needed - 1;
      for( ; number > 0 && i > decimal_point_pos; --i ) {
         *(begin + i) = (number % 10) + '0';
         number /= 10;
      }
      for( ; i > decimal_point_pos; --i ) {
         *(begin + i) = '0';
      }
      if( i == decimal_point_pos ) {
         *(begin + i) = '.';
         --i;
      }
      for( ; i >= after_minus_pos; --i ) {
         *(begin + i) = (number % 10) + '0';
         number /= 10;
      }
      if( i == 0 ) *(begin + i) = '-';

      return actual_end;
   }

} // namespace sysio
