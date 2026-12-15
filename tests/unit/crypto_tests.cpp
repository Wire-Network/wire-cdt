/**
 *  @file
 *  @copyright defined in sysio.cdt/LICENSE.txt
 */

#include <sysio/tester.hpp>
#include <sysio/crypto.hpp>
#include <sysio/crypto_ext.hpp>
#include <sysio/datastream.hpp>
#include <sysio/producer_schedule.hpp>

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <optional>
#include <set>
#include <type_traits>
#include <unordered_set>
#include <variant>
#include <vector>

using sysio::public_key;
using sysio::signature;
using namespace sysio::native;

namespace {
   constexpr size_t bls_variant_index = 5;   // BLS alternative of sysio::public_key and sysio::signature

   /// A BLS-tagged `Variant` whose payload, in its own allocation, is all zero except `value` at `position`.
   template<typename Variant>
   Variant bls_value( size_t position, uint8_t value ) {
      using bytes_type = typename std::variant_alternative_t<bls_variant_index, Variant>::element_type;
      bytes_type bytes{};
      bytes[position] = value;
      return Variant( std::in_place_index<bls_variant_index>, std::make_shared<bytes_type>( bytes ) );
   }
}

// Definitions in `sysio.cdt/libraries/sysio/crypto.hpp`
SYSIO_TEST_BEGIN(public_key_type_test)
   // -----------------------------------------------------
   // bool operator==(const public_key&, const public_key&)
   CHECK_EQUAL( (public_key(std::in_place_index<0>, std::array<uint8_t, 33>{})  == public_key(std::in_place_index<0>, std::array<uint8_t, 33>{})), true  )
   CHECK_EQUAL( (public_key(std::in_place_index<0>, std::array<uint8_t, 33>{1}) == public_key(std::in_place_index<0>, std::array<uint8_t, 33>{})), false )

   // -----------------------------------------------------
   // bool operator!=(const public_key&, const public_key&)
   CHECK_EQUAL( (public_key(std::in_place_index<0>, std::array<uint8_t, 33>{})  != public_key(std::in_place_index<0>, std::array<uint8_t, 33>{})), false )
   CHECK_EQUAL( (public_key(std::in_place_index<0>, std::array<uint8_t, 33>{1}) != public_key(std::in_place_index<0>, std::array<uint8_t, 33>{})), true  )
SYSIO_TEST_END

// operator< on public_key must match the chain's canonical key ordering, which
// is an UNSIGNED byte comparison (libfc's authority validate() -> less_comparator
// -> std::memcmp). ecc_public_key is std::array<uint8_t,33>, so std::array's
// lexicographical operator< compares unsigned and agrees with the chain. A signed
// `char` element would order any key byte >= 0x80 as negative and disagree, so a
// contract that sorts such keys into an authority would have updateauth reject it
// as unsorted. These cases pin the unsigned behavior (the regression guard the old
// equality-only test lacked).
SYSIO_TEST_BEGIN(public_key_ordering_test)
   auto ecc = []( uint8_t second_byte ) {
      std::array<uint8_t, 33> a{};
      a[0] = 0x02;              // compressed-point prefix (irrelevant to the test)
      a[1] = second_byte;       // first byte that actually differs below
      return public_key( std::in_place_index<0>, a );
   };
   const public_key hi = ecc( 0x80 );   // high bit set -> 128 unsigned, -128 signed
   const public_key lo = ecc( 0x01 );   //                   1 unsigned,    1 signed

   // Unsigned: 0x80 (128) > 0x01 (1). Signed char would invert both of these.
   CHECK_EQUAL( (lo < hi), true  )
   CHECK_EQUAL( (hi < lo), false )

   // Different variant index always orders by index first, regardless of bytes:
   // a K1 key (index 0) precedes an EM key (index 3) even though `hi`'s bytes are
   // larger than the empty EM key's.
   const public_key em_zero( std::in_place_index<3>, std::array<uint8_t, 33>{} );
   CHECK_EQUAL( (hi < em_zero), true  )
   CHECK_EQUAL( (em_zero < hi), false )
SYSIO_TEST_END

// Definitions in `sysio.cdt/libraries/sysio/crypto.hpp`
SYSIO_TEST_BEGIN(signature_type_test)
   // ---------------------------------------------------
   // bool operator==(const signature&, const signature&)
   CHECK_EQUAL( (signature(std::in_place_index<0>, std::array<char, 65>{})  == signature(std::in_place_index<0>, std::array<char, 65>{})), true  )
   CHECK_EQUAL( (signature(std::in_place_index<0>, std::array<char, 65>{1}) == signature(std::in_place_index<0>, std::array<char, 65>{})), false )

   // ---------------------------------------------------
   // bool operator!=(const signature&, const signature&)
   CHECK_EQUAL( (signature(std::in_place_index<0>, std::array<char, 65>{1}) != signature(std::in_place_index<0>, std::array<char, 65>{})), true  )
   CHECK_EQUAL( (signature(std::in_place_index<0>, std::array<char, 65>{})  != signature(std::in_place_index<0>, std::array<char, 65>{})), false )
SYSIO_TEST_END

// BLS alternatives of sysio::signature / sysio::public_key are std::shared_ptr,
// and variant deserialization starts the alternative null. Pins that unpacking
// allocates the storage and keeps every payload byte, that an absent payload
// unpacks null, and that a truncated payload aborts and leaves the holder unchanged.
SYSIO_TEST_BEGIN(bls_pack_roundtrip_test)
   using bls_signature_bytes  = sysio::bls_signature::element_type;
   using bls_public_key_bytes = sysio::bls_public_key::element_type;
   constexpr size_t bls_index    = 5;   // BLS alternative of both variants
   constexpr size_t header_bytes = 2;   // variant index + payload-present flag
   constexpr char   present      = 1;
   constexpr char   absent       = 0;
   constexpr char   read_past_end[] = "datastream attempted to read past the end";

   // Distinct bytes with the high bit set, so a dropped, shifted or zeroed byte shows.
   auto fill_pattern = []( auto& bytes ) {
      for ( size_t i = 0; i < bytes.size(); ++i ) bytes[i] = static_cast<uint8_t>( 0xff - i );
   };

   // CHECK_EQUAL is non-fatal: each buffer index or dereference below is guarded by the check before it.

   // --- signature: the 192 payload bytes survive pack -> unpack -> pack ---
   bls_signature_bytes sig_bytes{};
   fill_pattern( sig_bytes );
   const signature sig( std::in_place_index<bls_index>, std::make_shared<bls_signature_bytes>( sig_bytes ) );
   const std::vector<char> packed_sig = sysio::pack( sig );
   const bool sig_size_ok = packed_sig.size() == header_bytes + sig_bytes.size();
   CHECK_EQUAL( sig_size_ok, true )
   if ( sig_size_ok ) {
      CHECK_EQUAL( packed_sig[0], static_cast<char>( bls_index ) )
      CHECK_EQUAL( packed_sig[1], present )
   }
   {
      const signature unpacked = sysio::unpack<signature>( packed_sig );
      CHECK_EQUAL( unpacked.index(), bls_index )
      const sysio::bls_signature* held = std::get_if<bls_index>( &unpacked );
      const bool has_payload = held != nullptr && *held != nullptr;
      CHECK_EQUAL( has_payload, true )
      if ( has_payload )
         CHECK_EQUAL( (**held == sig_bytes), true )
      CHECK_EQUAL( (sysio::pack( unpacked ) == packed_sig), true )
   }

   // --- public key: the 96 payload bytes survive pack -> unpack -> pack ---
   bls_public_key_bytes key_bytes{};
   fill_pattern( key_bytes );
   const public_key key( std::in_place_index<bls_index>, std::make_shared<bls_public_key_bytes>( key_bytes ) );
   const std::vector<char> packed_key = sysio::pack( key );
   CHECK_EQUAL( packed_key.size(), header_bytes + key_bytes.size() )
   {
      const public_key unpacked = sysio::unpack<public_key>( packed_key );
      CHECK_EQUAL( unpacked.index(), bls_index )
      const sysio::bls_public_key* held = std::get_if<bls_index>( &unpacked );
      const bool has_payload = held != nullptr && *held != nullptr;
      CHECK_EQUAL( has_payload, true )
      if ( has_payload )
         CHECK_EQUAL( (**held == key_bytes), true )
      CHECK_EQUAL( (sysio::pack( unpacked ) == packed_key), true )
   }

   // --- absent payload: a BLS-tagged null signature unpacks null ---
   const signature null_sig( std::in_place_index<bls_index>, nullptr );
   const std::vector<char> packed_null = sysio::pack( null_sig );
   const bool null_size_ok = packed_null.size() == header_bytes;
   CHECK_EQUAL( null_size_ok, true )
   if ( null_size_ok )
      CHECK_EQUAL( packed_null[1], absent )
   {
      const signature unpacked = sysio::unpack<signature>( packed_null );
      CHECK_EQUAL( unpacked.index(), bls_index )
      CHECK_EQUAL( (std::get<bls_index>( unpacked ) == nullptr), true )
   }

   // --- reading into a holder that already has storage: replaces it, or resets it to null ---
   {
      const std::vector<char> bare_sig  = sysio::pack( std::get<bls_index>( sig ) );
      const std::vector<char> bare_null = sysio::pack( std::get<bls_index>( null_sig ) );
      sysio::bls_signature target = std::make_shared<bls_signature_bytes>();
      sysio::datastream<const char*> sig_ds( bare_sig.data(), bare_sig.size() );
      sig_ds >> target;
      const bool target_held = target != nullptr;
      CHECK_EQUAL( target_held, true )
      if ( target_held )
         CHECK_EQUAL( (*target == sig_bytes), true )
      sysio::datastream<const char*> null_ds( bare_null.data(), bare_null.size() );
      null_ds >> target;
      CHECK_EQUAL( (target == nullptr), true )
   }

   // --- truncated payload: the read aborts and leaves the holder unchanged, null or populated ---
   {
      std::vector<char> truncated( sig_bytes.size(), 0 );   // presence flag + 191 of the 192 payload bytes
      truncated[0] = present;
      // Holder and stream live outside CHECK_ASSERT, whose longjmp skips destructors inside the lambda.
      sysio::bls_signature target;
      sysio::datastream<const char*> ds( truncated.data(), truncated.size() );
      CHECK_ASSERT( read_past_end, ([&](){ ds >> target; }) )
      CHECK_EQUAL( (target == nullptr), true )

      constexpr uint8_t kept = 0x42;
      sysio::bls_public_key populated = std::make_shared<bls_public_key_bytes>();
      (*populated)[0] = kept;
      const bls_public_key_bytes* const original_storage = populated.get();
      const std::vector<char> flag_only{ present };   // presence flag, no payload
      sysio::datastream<const char*> flag_ds( flag_only.data(), flag_only.size() );
      CHECK_ASSERT( read_past_end, ([&](){ flag_ds >> populated; }) )
      CHECK_EQUAL( (populated.get() == original_storage), true )
      CHECK_EQUAL( ((*populated)[0] == kept), true )
   }
SYSIO_TEST_END

// BLS alternatives compare by their bytes, as the chain compares them (fc::crypto eq_comparator / less_comparator):
// the same bytes in separate allocations are equal, non-null values order by an unsigned byte comparison, and a null
// holder equals another null holder and orders before every non-null one. Values that order higher are allocated
// first, so an ordering that followed allocation addresses would not pass by accident.
SYSIO_TEST_BEGIN(bls_value_comparison_test)
   using bls_public_key_bytes = sysio::bls_public_key::element_type;
   constexpr size_t  first_byte = 0;
   constexpr size_t  last_byte  = std::tuple_size_v<bls_public_key_bytes> - 1;
   constexpr uint8_t low        = 0x01;
   constexpr uint8_t high       = 0x80;   // 128 unsigned, -128 signed

   const public_key high_key  = bls_value<public_key>( first_byte, high );
   const public_key low_key   = bls_value<public_key>( first_byte, low );
   const public_key low_key2  = bls_value<public_key>( first_byte, low );   // same bytes, separate allocation
   const public_key last_high = bls_value<public_key>( last_byte, high );   // differs from last_low in the last byte
   const public_key last_low  = bls_value<public_key>( last_byte, low );
   const public_key zero_key  = bls_value<public_key>( first_byte, 0 );
   const public_key null_key( std::in_place_index<bls_variant_index>, nullptr );
   const public_key null_key2( std::in_place_index<bls_variant_index>, nullptr );
   CHECK_EQUAL( (std::get<bls_variant_index>( low_key ).get() != std::get<bls_variant_index>( low_key2 ).get()), true )

   // --- equality: the same bytes are equal wherever they live; different bytes are not ---
   CHECK_EQUAL( (low_key == low_key2), true )
   CHECK_EQUAL( (low_key != low_key2), false )
   CHECK_EQUAL( (low_key == high_key), false )
   CHECK_EQUAL( (low_key != high_key), true )
   CHECK_EQUAL( (last_low == last_high), false )

   // --- ordering: unsigned bytes, decided by the first byte that differs, at any position ---
   CHECK_EQUAL( (low_key < high_key), true )
   CHECK_EQUAL( (high_key < low_key), false )
   CHECK_EQUAL( (last_low < last_high), true )
   CHECK_EQUAL( (last_high < last_low), false )
   CHECK_EQUAL( (last_high < low_key), true )   // first byte 0x00 < 0x01 decides before the last byte
   CHECK_EQUAL( (low_key < low_key2), false )
   CHECK_EQUAL( (low_key2 < low_key), false )

   // --- null: equals null, orders before every non-null value, including all-zero bytes ---
   CHECK_EQUAL( (null_key == null_key2), true )
   CHECK_EQUAL( (null_key != null_key2), false )
   CHECK_EQUAL( (null_key == zero_key), false )
   CHECK_EQUAL( (null_key < null_key2), false )
   CHECK_EQUAL( (null_key < zero_key), true )
   CHECK_EQUAL( (zero_key < null_key), false )

   // --- the variant index decides before the BLS bytes: a K1 key orders before any BLS key ---
   std::array<uint8_t, 33> k1_bytes{};
   k1_bytes.fill( 0xff );
   const public_key k1_key( std::in_place_index<0>, k1_bytes );
   CHECK_EQUAL( (k1_key < null_key), true )
   CHECK_EQUAL( (null_key < k1_key), false )

   // --- the alternative on its own, against another holder, a plain std::shared_ptr, and nullptr ---
   const sysio::bls_public_key& low_alt  = std::get<bls_variant_index>( low_key );
   const sysio::bls_public_key& low_alt2 = std::get<bls_variant_index>( low_key2 );
   const sysio::bls_public_key& high_alt = std::get<bls_variant_index>( high_key );
   const sysio::bls_public_key& null_alt = std::get<bls_variant_index>( null_key );
   CHECK_EQUAL( (low_alt == low_alt2), true )
   CHECK_EQUAL( (low_alt <= low_alt2), true )
   CHECK_EQUAL( (low_alt >= low_alt2), true )
   CHECK_EQUAL( (low_alt < high_alt), true )
   CHECK_EQUAL( (high_alt > low_alt), true )
   CHECK_EQUAL( (high_alt <= low_alt), false )
   CHECK_EQUAL( (null_alt < low_alt), true )
   const std::shared_ptr<bls_public_key_bytes> plain = std::make_shared<bls_public_key_bytes>( *low_alt );
   CHECK_EQUAL( (low_alt == plain), true )
   CHECK_EQUAL( (plain == low_alt), true )
   CHECK_EQUAL( (null_alt == nullptr), true )
   CHECK_EQUAL( (low_alt != nullptr), true )

   // --- signatures follow the same rules; the signature variant has no ordering, so its alternative is ordered ---
   const signature high_sig = bls_value<signature>( first_byte, high );
   const signature low_sig  = bls_value<signature>( first_byte, low );
   const signature low_sig2 = bls_value<signature>( first_byte, low );
   const signature null_sig( std::in_place_index<bls_variant_index>, nullptr );
   const signature null_sig2( std::in_place_index<bls_variant_index>, nullptr );
   CHECK_EQUAL( (low_sig == low_sig2), true )
   CHECK_EQUAL( (low_sig != high_sig), true )
   CHECK_EQUAL( (null_sig == null_sig2), true )
   CHECK_EQUAL( (null_sig == low_sig), false )
   CHECK_EQUAL( (std::get<bls_variant_index>( low_sig ) < std::get<bls_variant_index>( high_sig )), true )
   CHECK_EQUAL( (std::get<bls_variant_index>( high_sig ) < std::get<bls_variant_index>( low_sig )), false )
   CHECK_EQUAL( (std::get<bls_variant_index>( null_sig ) < std::get<bls_variant_index>( low_sig )), true )
SYSIO_TEST_END

// A std::set of public keys keeps one entry per distinct BLS key, so block_signing_authority_v0::is_valid() rejects an
// authority that lists the same BLS key twice, even when the two copies live in separate allocations. std::hash agrees
// with ==, so a std::unordered_set of BLS holders dedupes the same way.
SYSIO_TEST_BEGIN(bls_key_dedupe_test)
   constexpr size_t   first_byte = 0;
   constexpr uint8_t  low        = 0x01;
   constexpr uint8_t  high       = 0x80;
   constexpr uint16_t weight     = 1;
   constexpr uint32_t threshold  = 1;

   const public_key high_key  = bls_value<public_key>( first_byte, high );
   const public_key high_key2 = bls_value<public_key>( first_byte, high );   // same bytes, separate allocation
   const public_key low_key   = bls_value<public_key>( first_byte, low );
   const public_key null_key( std::in_place_index<bls_variant_index>, nullptr );
   const public_key null_key2( std::in_place_index<bls_variant_index>, nullptr );

   // --- std::set: one entry per distinct value, in value order ---
   const std::set<public_key> keys{ high_key, high_key2, low_key, null_key, null_key2 };
   CHECK_EQUAL( keys.size(), 3u )
   CHECK_EQUAL( keys.count( bls_value<public_key>( first_byte, high ) ), 1u )   // found from a fresh allocation
   const std::vector<public_key> ordered( keys.begin(), keys.end() );
   const std::vector<public_key> expected{ null_key, low_key, high_key };
   CHECK_EQUAL( (ordered == expected), true )

   // --- block_signing_authority_v0::is_valid ---
   const sysio::block_signing_authority_v0 duplicated{ threshold, { { high_key, weight }, { high_key2, weight } } };
   CHECK_EQUAL( duplicated.is_valid(), false )
   const sysio::block_signing_authority_v0 null_twice{ threshold, { { null_key, weight }, { null_key2, weight } } };
   CHECK_EQUAL( null_twice.is_valid(), false )
   const sysio::block_signing_authority_v0 distinct{ threshold, { { high_key, weight }, { low_key, weight } } };
   CHECK_EQUAL( distinct.is_valid(), true )
   // The chain takes at most 5 keys in one authority.
   sysio::block_signing_authority_v0 most{ threshold, {} };
   for ( uint8_t b = 1; b <= sysio::block_signing_authority_v0::max_keys; ++b )
      most.keys.push_back( { bls_value<public_key>( first_byte, b ), weight } );
   CHECK_EQUAL( most.is_valid(), true )
   most.keys.push_back( { bls_value<public_key>( first_byte, high ), weight } );
   CHECK_EQUAL( most.is_valid(), false )

   // --- std::hash / std::unordered_set: equal bytes hash alike, and every null holder hashes alike ---
   using key_hash = std::hash<sysio::bls_public_key>;
   const sysio::bls_public_key& high_alt  = std::get<bls_variant_index>( high_key );
   const sysio::bls_public_key& high_alt2 = std::get<bls_variant_index>( high_key2 );
   const sysio::bls_public_key& low_alt   = std::get<bls_variant_index>( low_key );
   const sysio::bls_public_key& null_alt  = std::get<bls_variant_index>( null_key );
   const sysio::bls_public_key& null_alt2 = std::get<bls_variant_index>( null_key2 );
   CHECK_EQUAL( (key_hash{}( high_alt ) == key_hash{}( high_alt2 )), true )
   CHECK_EQUAL( (key_hash{}( null_alt ) == key_hash{}( null_alt2 )), true )
   const std::unordered_set<sysio::bls_public_key> unique_alts{ high_alt, high_alt2, low_alt, null_alt, null_alt2 };
   CHECK_EQUAL( unique_alts.size(), 3u )
   CHECK_EQUAL( unique_alts.count( std::get<bls_variant_index>( bls_value<public_key>( first_byte, high ) ) ), 1u )

   const signature low_sig  = bls_value<signature>( first_byte, low );
   const signature low_sig2 = bls_value<signature>( first_byte, low );
   const std::unordered_set<sysio::bls_signature> unique_sigs{ std::get<bls_variant_index>( low_sig ),
                                                                std::get<bls_variant_index>( low_sig2 ) };
   CHECK_EQUAL( unique_sigs.size(), 1u )
SYSIO_TEST_END

// Deserializing into a holder gives it new storage, so a copy that shared the old storage keeps its bytes and a
// std::set holding that copy keeps its order and still finds it.
SYSIO_TEST_BEGIN(bls_decode_into_copy_test)
   constexpr size_t  first_byte = 0;
   constexpr uint8_t low        = 0x01;
   constexpr uint8_t mid        = 0x02;
   constexpr uint8_t high       = 0x03;

   const public_key low_key    = bls_value<public_key>( first_byte, low );
   const public_key mid_key    = bls_value<public_key>( first_byte, mid );
   const public_key high_key   = bls_value<public_key>( first_byte, high );
   const public_key high_fresh = bls_value<public_key>( first_byte, high );   // high_key's bytes, own storage
   const std::set<public_key> keys{ mid_key, high_key };

   sysio::bls_public_key copy = std::get<bls_variant_index>( high_key );   // shares high_key's storage
   CHECK_EQUAL( (copy.get() == std::get<bls_variant_index>( high_key ).get()), true )
   const std::vector<char> packed_low = sysio::pack( std::get<bls_variant_index>( low_key ) );
   sysio::datastream<const char*> ds( packed_low.data(), packed_low.size() );
   ds >> copy;

   CHECK_EQUAL( (copy == std::get<bls_variant_index>( low_key )), true )
   CHECK_EQUAL( (high_key == high_fresh), true )   // the original keeps its bytes
   CHECK_EQUAL( keys.count( high_fresh ), 1u )
   const std::vector<public_key> ordered( keys.begin(), keys.end() );
   const std::vector<public_key> expected{ mid_key, high_fresh };
   CHECK_EQUAL( (ordered == expected), true )
SYSIO_TEST_END

// A plain std::shared_ptr of either BLS byte array serializes as the holder does: a presence flag, then the bytes.
SYSIO_TEST_BEGIN(bls_plain_pointer_pack_test)
   using bls_public_key_bytes = sysio::bls_public_key::element_type;
   using bls_signature_bytes  = sysio::bls_signature::element_type;
   using plain_key_ptr        = std::shared_ptr<bls_public_key_bytes>;
   using plain_sig_ptr        = std::shared_ptr<bls_signature_bytes>;
   constexpr uint8_t fill = 0xa5;

   bls_public_key_bytes key_bytes{};
   key_bytes.fill( fill );
   auto plain_key = std::make_shared<bls_public_key_bytes>( key_bytes );   // deduced as the plain std::shared_ptr
   static_assert( std::is_same_v<decltype( plain_key ), plain_key_ptr> );
   const std::vector<char> packed_key = sysio::pack( plain_key );
   CHECK_EQUAL( (packed_key == sysio::pack( sysio::bls_public_key( plain_key ) )), true )
   const plain_key_ptr unpacked_key = sysio::unpack<plain_key_ptr>( packed_key );
   CHECK_EQUAL( (unpacked_key != nullptr), true )
   if ( unpacked_key )
      CHECK_EQUAL( (*unpacked_key == key_bytes), true )

   bls_signature_bytes sig_bytes{};
   sig_bytes.fill( fill );
   auto plain_sig = std::make_shared<bls_signature_bytes>( sig_bytes );
   static_assert( std::is_same_v<decltype( plain_sig ), plain_sig_ptr> );
   const std::vector<char> packed_sig = sysio::pack( plain_sig );
   CHECK_EQUAL( (packed_sig == sysio::pack( sysio::bls_signature( plain_sig ) )), true )
   const plain_sig_ptr unpacked_sig = sysio::unpack<plain_sig_ptr>( packed_sig );
   CHECK_EQUAL( (unpacked_sig != nullptr), true )
   if ( unpacked_sig )
      CHECK_EQUAL( (*unpacked_sig == sig_bytes), true )

   // --- a null plain pointer packs as an absent payload and unpacks null ---
   const plain_sig_ptr null_sig;
   const std::vector<char> packed_null = sysio::pack( null_sig );
   CHECK_EQUAL( (packed_null == sysio::pack( sysio::bls_signature() )), true )
   CHECK_EQUAL( (sysio::unpack<plain_sig_ptr>( packed_null ) == nullptr), true )
SYSIO_TEST_END

// Exercises the recover_key / try_recover_key wrappers end to end against a
// stubbed host intrinsic (set_intrinsic): wrapper -> ::recover_key -> the
// native intrinsic table -> datastream unpack. Pins the host return-code
// contract the wrappers depend on: a non-negative result is the recovered
// public key's packed size; a negative result is a contract-observable
// failure. recover_key aborts on failure; try_recover_key surfaces it as
// std::nullopt without trapping.
SYSIO_TEST_BEGIN(try_recover_key_test)
   // Deterministic K1 public key (variant index 0) round-tripped through the
   // stub so the recovered key is checkable without a real secp256k1 vector.
   std::array<uint8_t, 33> raw{};
   for ( size_t i = 0; i < raw.size(); ++i ) raw[i] = static_cast<uint8_t>(i + 1);
   const public_key expected( std::in_place_index<0>, raw );
   const std::vector<char> packed = sysio::pack( expected );

   std::array<uint8_t, 32> digest_bytes{};
   for ( size_t i = 0; i < digest_bytes.size(); ++i ) digest_bytes[i] = static_cast<uint8_t>(0xa0 + i);
   const sysio::checksum256 digest( digest_bytes );
   const signature sig( std::in_place_index<0>, std::array<char, 65>{} );
   const std::vector<char> packed_sig = sysio::pack( sig );

   // --- success: host returns the packed key's full size and copies what fits (the KV buffer rule) ---
   intrinsics::set_intrinsic<intrinsics::recover_key>(
      [&]( const char* dig, uint32_t dig_len, const char* sig_data, uint32_t sig_len, char* pub,
           uint32_t publen ) -> int32_t {
         CHECK_EQUAL( dig_len, digest_bytes.size() )
         CHECK_EQUAL( std::memcmp( dig, digest_bytes.data(), digest_bytes.size() ), 0 )
         CHECK_EQUAL( sig_len, packed_sig.size() )
         CHECK_EQUAL( std::memcmp( sig_data, packed_sig.data(), packed_sig.size() ), 0 )
         std::memcpy( pub, packed.data(), std::min<size_t>( publen, packed.size() ) );
         return static_cast<int32_t>( packed.size() );
      } );
   {
      auto recovered = sysio::try_recover_key( digest, sig );
      CHECK_EQUAL( recovered.has_value(), true )
      // CHECK_EQUAL is non-fatal; guard the deref so a regression reports a
      // clean failure instead of dereferencing an empty optional (UB).
      if ( recovered )
         CHECK_EQUAL( (*recovered == expected), true )
      CHECK_EQUAL( (sysio::recover_key( digest, sig ) == expected), true )
   }

   // --- failure: host signals a contract-observable failure (rc < 0) ---
   intrinsics::set_intrinsic<intrinsics::recover_key>(
      []( const char*, uint32_t, const char*, uint32_t, char*, uint32_t ) -> int32_t {
         return -1;
      } );
   {
      auto recovered = sysio::try_recover_key( digest, sig );
      CHECK_EQUAL( recovered.has_value(), false )                    // clean nullopt, no trap
      CHECK_ASSERT( "unable to recover public key from signature",
         ([&](){ sysio::recover_key( digest, sig ); }) )
   }
SYSIO_TEST_END

// The hash wrappers pass each digest as a (pointer, length) pair of the algorithm's exact size, and return or
// compare its bytes in order.
SYSIO_TEST_BEGIN(hash_wrappers_test)
   const char data[] = "abc";
   /// A stub hash: byte i of the digest is `seed + i`, after checking the data and the digest size.
   auto stub_hash = [&]( uint32_t expected_size, uint8_t seed ) {
      return [&data, expected_size, seed]( const char* d, uint32_t length, char* hash, uint32_t hash_len ) {
         CHECK_EQUAL( d == data, true )
         CHECK_EQUAL( length, 3u )
         CHECK_EQUAL( hash_len, expected_size )
         for ( uint32_t i = 0; i < hash_len; ++i ) hash[i] = static_cast<char>( seed + i );
      };
   };
   /// The digest `stub_hash` writes, as a checksum.
   auto expected_digest = []<size_t Size>( std::integral_constant<size_t, Size>, uint8_t seed ) {
      std::array<uint8_t, Size> bytes{};
      for ( size_t i = 0; i < Size; ++i ) bytes[i] = static_cast<uint8_t>( seed + i );
      return sysio::fixed_bytes<Size>( bytes );
   };
   intrinsics::set_intrinsic<intrinsics::sha256>( stub_hash( 32, 1 ) );
   intrinsics::set_intrinsic<intrinsics::sha1>( stub_hash( 20, 2 ) );
   intrinsics::set_intrinsic<intrinsics::sha512>( stub_hash( 64, 3 ) );
   intrinsics::set_intrinsic<intrinsics::ripemd160>( stub_hash( 20, 4 ) );
   CHECK_EQUAL( sysio::sha256( data, 3 ) == expected_digest( std::integral_constant<size_t, 32>{}, 1 ), true )
   CHECK_EQUAL( sysio::sha1( data, 3 ) == expected_digest( std::integral_constant<size_t, 20>{}, 2 ), true )
   CHECK_EQUAL( sysio::sha512( data, 3 ) == expected_digest( std::integral_constant<size_t, 64>{}, 3 ), true )
   CHECK_EQUAL( sysio::ripemd160( data, 3 ) == expected_digest( std::integral_constant<size_t, 20>{}, 4 ), true )

   /// A stub assert-hash: checks the digest it is given is `seed + i` per byte, of the expected size.
   uint32_t asserts = 0;
   auto stub_assert = [&]( uint32_t expected_size, uint8_t seed ) {
      return [&data, &asserts, expected_size, seed]( const char* d, uint32_t length, const char* hash, uint32_t hash_len ) {
         CHECK_EQUAL( d == data, true )
         CHECK_EQUAL( length, 3u )
         CHECK_EQUAL( hash_len, expected_size )
         for ( uint32_t i = 0; i < hash_len; ++i ) CHECK_EQUAL( hash[i], static_cast<char>( seed + i ) )
         ++asserts;
      };
   };
   intrinsics::set_intrinsic<intrinsics::assert_sha256>( stub_assert( 32, 5 ) );
   intrinsics::set_intrinsic<intrinsics::assert_sha1>( stub_assert( 20, 6 ) );
   intrinsics::set_intrinsic<intrinsics::assert_sha512>( stub_assert( 64, 7 ) );
   intrinsics::set_intrinsic<intrinsics::assert_ripemd160>( stub_assert( 20, 8 ) );
   sysio::assert_sha256( data, 3, expected_digest( std::integral_constant<size_t, 32>{}, 5 ) );
   sysio::assert_sha1( data, 3, expected_digest( std::integral_constant<size_t, 20>{}, 6 ) );
   sysio::assert_sha512( data, 3, expected_digest( std::integral_constant<size_t, 64>{}, 7 ) );
   sysio::assert_ripemd160( data, 3, expected_digest( std::integral_constant<size_t, 20>{}, 8 ) );
   CHECK_EQUAL( asserts, 4u )
SYSIO_TEST_END

/// Pin six-argument forwarding, borrowed-buffer identity, early exit, and abort propagation.
SYSIO_TEST_BEGIN(ed25519_verify_test)
   using namespace sysio; // Both extension headers must leave the three- and six-argument calls unambiguous.
   using verify_function = int32_t (*)(std::span<const char>, std::span<const char>, std::span<const char>);
   static_assert(std::is_same_v<decltype(&sysio::ed25519_verify), verify_function>);
   using c_verify_function = int32_t (*)(const char*, uint32_t, const char*, uint32_t, const char*, uint32_t);
   static_assert(std::is_same_v<decltype(&::ed25519_verify), c_verify_function>);
   constexpr int32_t success = 0;
   constexpr int32_t failure = -1;
   constexpr uint32_t signature_size = 64;
   constexpr uint32_t key_size = 32;
   constexpr char abort_message[] = "Ed25519 host abort";
   const std::array<char, signature_size> signature{};
   const std::array<char, key_size> key{};
   const char binary[] = {'a', '\0', static_cast<char>(0xff)};
   const sysio::ed25519_signature_view entry{binary, signature, key};
   const auto previous = intrinsics::get_intrinsic<intrinsics::ed25519_verify>();
   uint32_t calls = 0;
   uint32_t fail_at = 0;
   // The host order is message, signature, key.
   intrinsics::set_intrinsic<intrinsics::ed25519_verify>(
      [&](const char* msg, uint32_t msg_len, const char* sig, uint32_t sig_len,
          const char* pub, uint32_t pub_len) -> int32_t {
         CHECK_EQUAL(sig == signature.data(), true)
         CHECK_EQUAL(sig_len, signature.size())
         CHECK_EQUAL(pub == key.data(), true)
         CHECK_EQUAL(pub_len, key.size())
         CHECK_EQUAL(msg == binary, true)
         CHECK_EQUAL(msg_len, sizeof(binary))
         ++calls;
         return calls == fail_at ? failure : success;
      });
   CHECK_EQUAL(ed25519_verify(binary, signature, key), success)
   fail_at = calls + 1;
   CHECK_EQUAL(sysio::ed25519_verify(binary, signature, key), failure)
   CHECK_EQUAL(calls, 2u)
   CHECK_EQUAL(ed25519_verify(binary, sizeof(binary), signature.data(), signature_size, key.data(), key_size), success)
   fail_at = calls + 1;
   CHECK_EQUAL(ed25519_verify(binary, sizeof(binary), signature.data(), signature_size, key.data(), key_size), failure)
   CHECK_EQUAL(calls, 4u)
   calls = 0;
   CHECK_EQUAL(sysio::ed25519_verify_batch({}), failure)
   CHECK_EQUAL(calls, 0u)
   for (uint32_t count : {1u, 24u, 68u}) {
      const std::vector<sysio::ed25519_signature_view> entries(count, entry);
      calls = fail_at = 0;
      CHECK_EQUAL(sysio::ed25519_verify_batch(entries), success)
      CHECK_EQUAL(calls, count)
      for (uint32_t position : {1u, count / 2 + 1, count}) {
         calls = 0;
         fail_at = position;
         CHECK_EQUAL(sysio::ed25519_verify_batch(entries), failure)
         CHECK_EQUAL(calls, position)
      }
   }
   intrinsics::set_intrinsic<intrinsics::ed25519_verify>(
      [&](const char*, uint32_t, const char*, uint32_t, const char*, uint32_t) -> int32_t {
         sysio::check(false, abort_message);
         return failure;
      });
   CHECK_ASSERT(abort_message, ([&]() { sysio::ed25519_verify_batch({&entry, 1}); }))
   CHECK_ASSERT(abort_message, ([]() { sysio::ed25519_verify({}, {}, {}); }))
   intrinsics::set_intrinsic<intrinsics::ed25519_verify>(previous);
SYSIO_TEST_END

int main(int argc, char* argv[]) {
   bool verbose = false;
   if( argc >= 2 && std::strcmp( argv[1], "-v" ) == 0 ) {
      verbose = true;
   }
   silence_output(!verbose);

   SYSIO_TEST(public_key_type_test)
   SYSIO_TEST(public_key_ordering_test)
   SYSIO_TEST(signature_type_test)
   SYSIO_TEST(bls_pack_roundtrip_test)
   SYSIO_TEST(bls_value_comparison_test)
   SYSIO_TEST(bls_key_dedupe_test)
   SYSIO_TEST(bls_decode_into_copy_test)
   SYSIO_TEST(bls_plain_pointer_pack_test)
   SYSIO_TEST(try_recover_key_test)
   SYSIO_TEST(hash_wrappers_test)
   SYSIO_TEST(ed25519_verify_test)
   return has_failed();
}
