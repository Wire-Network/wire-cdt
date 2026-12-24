/**
 *  @file
 *  Tests the privileged and transaction wrappers rebuilt on the pre-launch host interface: blockchain parameters
 *  through get/set_parameters_packed and their ids, set_proposed_producers taking producer authorities, the
 *  producer_key conversion, the feature-digest wrappers, and get_action by index.
 */
#include <sysio/privileged.hpp>
#include <sysio/producer_schedule.hpp>
#include <sysio/system.hpp>
#include <sysio/transaction.hpp>
#include <sysio/tester.hpp>

#include <algorithm>
#include <array>
#include <cstring>
#include <string>
#include <vector>

using namespace sysio::native;
using sysio::blockchain_parameters;
using sysio::producer_authority;
using sysio::producer_key;

namespace {
   /// Number of chain configuration parameters (ids 0 to 17).
   constexpr uint32_t parameter_count = 18;

   /// A parameter set with a distinct value in every field.
   blockchain_parameters sample_parameters() {
      blockchain_parameters p{};
      p.max_block_net_usage          = 0x0102030405060708ULL;
      p.target_block_net_usage_pct   = 1001;
      p.max_transaction_net_usage    = 1002;
      p.net_usage_leeway             = 1003;
      p.max_block_cpu_usage          = 1004;
      p.target_block_cpu_usage_pct   = 1005;
      p.max_transaction_cpu_usage    = 1006;
      p.min_transaction_cpu_usage    = 1007;
      p.max_transaction_lifetime     = 1008;
      p.max_inline_action_size       = 1009;
      p.max_inline_action_depth      = 1010;
      p.max_authority_depth          = 1011;
      p.max_action_return_value_size = 1012;
      p.max_kv_key_size              = 1013;
      p.max_kv_value_size            = 1014;
      p.max_kv_secondary_key_size    = 1015;
      p.notify_cpu_stipend           = 1016;
      p.max_transaction_inline_bytes = 1017;
      return p;
   }

   /// Appends `value` little-endian.
   template <typename T>
   void put( std::string& out, T value ) {
      for ( size_t i = 0; i < sizeof(T); ++i ) out += static_cast<char>( value >> ( 8 * i ) );
   }

   /// The set_parameters_packed layout of `p`, built by hand from the ids in the pre-launch ABI.
   std::string packed_parameters( const blockchain_parameters& p ) {
      std::string out;
      out += static_cast<char>( parameter_count );
      out += char( 0 );  put( out, p.max_block_net_usage );
      out += char( 1 );  put( out, p.target_block_net_usage_pct );
      out += char( 2 );  put( out, p.max_transaction_net_usage );
      out += char( 3 );  put( out, p.net_usage_leeway );
      out += char( 4 );  put( out, p.max_block_cpu_usage );
      out += char( 5 );  put( out, p.target_block_cpu_usage_pct );
      out += char( 6 );  put( out, p.max_transaction_cpu_usage );
      out += char( 7 );  put( out, p.min_transaction_cpu_usage );
      out += char( 8 );  put( out, p.max_transaction_lifetime );
      out += char( 9 );  put( out, p.max_inline_action_size );
      out += char( 10 ); put( out, p.max_inline_action_depth );
      out += char( 11 ); put( out, p.max_authority_depth );
      out += char( 12 ); put( out, p.max_action_return_value_size );
      out += char( 13 ); put( out, p.max_kv_key_size );
      out += char( 14 ); put( out, p.max_kv_value_size );
      out += char( 15 ); put( out, p.max_kv_secondary_key_size );
      out += char( 16 ); put( out, p.notify_cpu_stipend );
      out += char( 17 ); put( out, p.max_transaction_inline_bytes );
      return out;
   }

   /// Answers get_parameters_packed with `reply`, under the host's buffer rule: copies what fits, returns the size.
   void reply_parameters( const std::string& reply, std::string* request = nullptr ) {
      intrinsics::set_intrinsic<intrinsics::get_parameters_packed>(
         [reply, request]( const char* ids, uint32_t ids_size, char* out, uint32_t out_size ) -> uint32_t {
            if ( request ) *request = std::string( ids, ids_size );
            std::memcpy( out, reply.data(), std::min<size_t>( out_size, reply.size() ) );
            return reply.size();
         } );
   }

   sysio::public_key test_key( uint8_t seed ) {
      std::array<uint8_t, 33> raw{};
      for ( size_t i = 0; i < raw.size(); ++i ) raw[i] = static_cast<uint8_t>( seed + i );
      return sysio::public_key( std::in_place_index<0>, raw );
   }
}

// set_blockchain_parameters sends every id 0..17 with its value packed as its own type.
SYSIO_TEST_BEGIN(set_blockchain_parameters_test)
   std::string sent;
   intrinsics::set_intrinsic<intrinsics::set_parameters_packed>(
      [&]( const char* data, uint32_t size ) { sent.assign( data, size ); } );
   const blockchain_parameters params = sample_parameters();
   sysio::set_blockchain_parameters( params );
   CHECK_EQUAL( sent, packed_parameters( params ) )
   CHECK_EQUAL( sent.size(), 91u ) // the count, 18 one-byte ids, and the values: one u64, fifteen u32, two u16
SYSIO_TEST_END

// set_wasm_parameters and get_wasm_parameters pack version 0, then the eleven limits little-endian.
SYSIO_TEST_BEGIN(wasm_parameters_test)
   const sysio::wasm_parameters params{ 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 0x01020304 };
   std::string packed( 4, '\0' );
   for ( const uint32_t v : { 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 0x01020304u } )
      for ( int i = 0; i < 4; ++i ) packed += static_cast<char>( v >> ( 8 * i ) );
   CHECK_EQUAL( packed.size(), 48u )

   std::string sent;
   intrinsics::set_intrinsic<intrinsics::set_wasm_parameters_packed>(
      [&]( const char* data, uint32_t size ) { sent.assign( data, size ); } );
   sysio::set_wasm_parameters( params );
   CHECK_EQUAL( sent, packed )

   uint32_t asked_version = 1;
   std::string reply = packed;
   intrinsics::set_intrinsic<intrinsics::get_wasm_parameters_packed>(
      [&]( char* out, uint32_t size, uint32_t max_version ) -> uint32_t {
         asked_version = max_version;
         std::memcpy( out, reply.data(), std::min<size_t>( size, reply.size() ) );
         return reply.size();
      } );
   CHECK_EQUAL( sysio::pack( sysio::get_wasm_parameters() ) == sysio::pack( params ), true )
   CHECK_EQUAL( asked_version, 0u )

   // Another version or size fails the action.
   reply[0] = 1;
   CHECK_ASSERT( "get_wasm_parameters: unexpected reply", []() { sysio::get_wasm_parameters(); } );
   reply = packed + "x";
   CHECK_ASSERT( "get_wasm_parameters: unexpected reply", []() { sysio::get_wasm_parameters(); } );
SYSIO_TEST_END

// get_blockchain_parameters asks for every id and reads each value back by id.
SYSIO_TEST_BEGIN(get_blockchain_parameters_test)
   const blockchain_parameters expected = sample_parameters();
   std::string request;
   reply_parameters( packed_parameters( expected ), &request );
   blockchain_parameters got{};
   sysio::get_blockchain_parameters( got );
   std::string expected_request( 1, static_cast<char>( parameter_count ) );
   for ( uint32_t id = 0; id < parameter_count; ++id ) expected_request += static_cast<char>( id );
   CHECK_EQUAL( request, expected_request )
   CHECK_EQUAL( sysio::pack( got ) == sysio::pack( expected ), true )

   // Order-independent: the reply may list the ids in any order.
   {
      const std::string in_order = packed_parameters( expected );
      std::string reversed( 1, in_order[0] );
      // Entries are (id, value) of varying widths; rebuild them last to first.
      std::vector<std::string> entries;
      size_t pos = 1;
      for ( uint32_t id = 0; id < parameter_count; ++id ) {
         const size_t width = id == 0 ? 8 : ( id == 10 || id == 11 ) ? 2 : 4;
         entries.push_back( in_order.substr( pos, 1 + width ) );
         pos += 1 + width;
      }
      for ( auto it = entries.rbegin(); it != entries.rend(); ++it ) reversed += *it;
      reply_parameters( reversed );
      blockchain_parameters from_reversed{};
      sysio::get_blockchain_parameters( from_reversed );
      CHECK_EQUAL( sysio::pack( from_reversed ) == sysio::pack( expected ), true )
   }

   // A reply that is not exactly one value per id fails the action.
   {
      std::string short_reply = packed_parameters( expected );
      short_reply.pop_back();
      reply_parameters( short_reply );
      CHECK_ASSERT( "get_blockchain_parameters: unexpected size of the packed parameters",
                    [&]() { sysio::get_blockchain_parameters( got ); } );

      std::string wrong_count = packed_parameters( expected );
      wrong_count[0] = static_cast<char>( parameter_count - 1 );
      reply_parameters( wrong_count );
      CHECK_ASSERT( "get_blockchain_parameters: unexpected number of packed parameters",
                    [&]() { sysio::get_blockchain_parameters( got ); } );

      std::string unknown_id = packed_parameters( expected );
      unknown_id[1] = static_cast<char>( 99 ); // first entry's id
      reply_parameters( unknown_id );
      CHECK_ASSERT( "get_blockchain_parameters: unknown parameter id",
                    [&]() { sysio::get_blockchain_parameters( got ); } );

      std::string duplicate = packed_parameters( expected );
      duplicate[1 + 1 + 8] = 0; // the second entry's id (after the count and the 8-byte id 0 entry) claims id 0
      reply_parameters( duplicate );
      CHECK_ASSERT( "get_blockchain_parameters: duplicate parameter id",
                    [&]() { sysio::get_blockchain_parameters( got ); } );
   }
SYSIO_TEST_END

// set_proposed_producers packs the authorities as the chain reads them and returns nothing.
SYSIO_TEST_BEGIN(set_proposed_producers_test)
   std::vector<producer_authority> schedule = {
      producer_authority{ sysio::name( "alice" ),
                          sysio::block_signing_authority_v0{ 2, { { test_key( 1 ), 1 }, { test_key( 2 ), 1 } } } },
      producer_authority{ sysio::name( "bob" ), sysio::block_signing_authority_v0{ 1, { { test_key( 3 ), 1 } } } } };
   std::vector<char> sent;
   intrinsics::set_intrinsic<intrinsics::set_proposed_producers>(
      [&]( const char* data, uint32_t size ) { sent.assign( data, data + size ); } );
   static_assert( std::is_void_v<decltype( sysio::set_proposed_producers( schedule ) )> );
   sysio::set_proposed_producers( schedule );
   CHECK_EQUAL( sent == sysio::pack( schedule ), true )
SYSIO_TEST_END

// to_producer_authority builds what the chain used to build from the legacy producer_key format.
SYSIO_TEST_BEGIN(producer_key_conversion_test)
   const producer_key key{ sysio::name( "carol" ), test_key( 7 ) };
   const producer_authority authority = sysio::to_producer_authority( key );
   CHECK_EQUAL( authority.producer_name == sysio::name( "carol" ), true )
   const auto& v0 = std::get<sysio::block_signing_authority_v0>( authority.authority );
   CHECK_EQUAL( v0.threshold, 1u )
   CHECK_EQUAL( v0.keys.size(), 1u )
   CHECK_EQUAL( v0.keys[0].key == test_key( 7 ), true )
   CHECK_EQUAL( v0.keys[0].weight, 1 )
   CHECK_EQUAL( v0.is_valid(), true )

   const std::vector<producer_key> keys = { { sysio::name( "zed" ), test_key( 1 ) },
                                            { sysio::name( "amy" ), test_key( 2 ) } };
   const std::vector<producer_authority> authorities = sysio::to_producer_authorities( keys );
   CHECK_EQUAL( authorities.size(), 2u )
   // Order is kept, not sorted.
   CHECK_EQUAL( authorities[0].producer_name == sysio::name( "zed" ), true )
   CHECK_EQUAL( authorities[1].producer_name == sysio::name( "amy" ), true )
   CHECK_EQUAL( sysio::pack( authorities[1] ) == sysio::pack( sysio::to_producer_authority( keys[1] ) ), true )
   CHECK_EQUAL( sysio::to_producer_authorities( {} ).empty(), true )
SYSIO_TEST_END

// The feature-digest wrappers pass the 32 digest bytes with their length.
SYSIO_TEST_BEGIN(feature_digest_test)
   std::array<uint8_t, 32> raw{};
   for ( size_t i = 0; i < raw.size(); ++i ) raw[i] = static_cast<uint8_t>( 0x40 + i );
   const sysio::checksum256 digest( raw );
   uint32_t calls = 0;
   auto check_digest = [&]( const char* data, uint32_t size ) {
      CHECK_EQUAL( size, 32u )
      CHECK_EQUAL( std::memcmp( data, raw.data(), raw.size() ), 0 )
      ++calls;
   };
   intrinsics::set_intrinsic<intrinsics::is_feature_activated>( [&]( const char* data, uint32_t size ) {
      check_digest( data, size );
      return true;
   } );
   intrinsics::set_intrinsic<intrinsics::preactivate_feature>( check_digest );
   CHECK_EQUAL( sysio::is_feature_activated( digest ), true )
   sysio::preactivate_feature( digest );
   CHECK_EQUAL( calls, 2u )
SYSIO_TEST_END

// get_action takes only the index; -1 from the host is an index out of range.
SYSIO_TEST_BEGIN(get_action_test)
   const sysio::action expected( sysio::permission_level{ sysio::name( "alice" ), sysio::name( "active" ) },
                                 sysio::name( "sysio.token" ), sysio::name( "transfer" ), uint64_t{ 42 } );
   const std::vector<char> packed = sysio::pack( expected );
   intrinsics::set_intrinsic<intrinsics::get_action>( [&]( uint32_t index, char* buffer, uint32_t size ) -> int32_t {
      if ( index != 3 )
         return -1;
      std::memcpy( buffer, packed.data(), std::min<size_t>( size, packed.size() ) );
      return static_cast<int32_t>( packed.size() );
   } );
   CHECK_EQUAL( sysio::pack( sysio::get_action( 3 ) ) == packed, true )
   CHECK_ASSERT( "get_action: action index out of range", []() { sysio::get_action( 0 ); } );
SYSIO_TEST_END

int main(int argc, char* argv[]) {
   bool verbose = false;
   if( argc >= 2 && std::strcmp( argv[1], "-v" ) == 0 ) {
      verbose = true;
   }
   silence_output(!verbose);

   SYSIO_TEST(set_blockchain_parameters_test)
   SYSIO_TEST(get_blockchain_parameters_test)
   SYSIO_TEST(wasm_parameters_test)
   SYSIO_TEST(set_proposed_producers_test)
   SYSIO_TEST(producer_key_conversion_test)
   SYSIO_TEST(feature_digest_test)
   SYSIO_TEST(get_action_test)
   return has_failed();
}
