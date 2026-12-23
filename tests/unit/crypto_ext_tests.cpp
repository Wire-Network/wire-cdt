/**
 *  @file
 *  @copyright defined in sysio.cdt/LICENSE.txt
 */

#include <sysio/tester.hpp>
#include <sysio/crypto_ext.hpp>
#include <sysio/crypto_bls_ext.hpp>
#include <sysio/chain_conversions.hpp>

#include <array>
#include <cstring>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using namespace sysio::native;

// Definitions in `sysio.cdt/libraries/sysio/crypto_ext.hpp`
SYSIO_TEST_BEGIN(ec_point_test)
   std::string x_str = "0123456789abcdeffedcba9876543210";
   std::string y_str = "fedcba98765432100123456789abcdef";
   std::string serialized_str = "0123456789abcdeffedcba9876543210fedcba98765432100123456789abcdef";
   std::vector<char> x( x_str.begin(), x_str.end() );
   std::vector<char> y( y_str.begin(), y_str.end() );
   std::vector<char> serialized( serialized_str.begin(), serialized_str.end() );

   sysio::ec_point point{x, y};
   auto point_serialized = point.serialized();
   CHECK_EQUAL( serialized, point_serialized );

   sysio::ec_point point_from_serialized {point_serialized};
   CHECK_EQUAL( point_from_serialized.serialized(), point_serialized);

   sysio::ec_point_view view{x.data(), static_cast<uint32_t>(x.size()), y.data(), static_cast<uint32_t>(y.size())};
   auto view_serialized = view.serialized();
   CHECK_EQUAL( serialized, view_serialized );

   sysio::ec_point_view view1{ view_serialized };
   CHECK_EQUAL( view1.serialized(), view_serialized );

   sysio::ec_point_view view2{ point };
   CHECK_EQUAL( view2.serialized(), serialized );
SYSIO_TEST_END

SYSIO_TEST_BEGIN(g1_point_test)
   std::vector<char> chars_1(1), chars_32(32), chars_33(33), chars_64(64), chars_65(65);

   CHECK_EQUAL( (sysio::g1_point{chars_32, chars_32}.serialized().size()), 64 );
   CHECK_ASSERT( "point size must match", ([&]() {sysio::g1_point{chars_1, chars_1};}) );
   CHECK_ASSERT( "point size must match", ([&]() {sysio::g1_point{chars_33, chars_33};}) );
   CHECK_ASSERT( "x's size must be equal to y's", ([&]() {sysio::g1_point{chars_32, chars_33};}) );

   CHECK_EQUAL( (sysio::g1_point_view{chars_32.data(), static_cast<uint32_t>(chars_32.size()), chars_32.data(), static_cast<uint32_t>(chars_32.size())}.size), 32 );

   CHECK_ASSERT( "point size must match", ([&]() {sysio::g1_point_view{chars_1.data(), static_cast<uint32_t>(chars_1.size()), chars_1.data(), static_cast<uint32_t>(chars_1.size())};}) );
   CHECK_ASSERT( "point size must match", ([&]() {sysio::g1_point_view{chars_33.data(), static_cast<uint32_t>(chars_33.size()), chars_33.data(), static_cast<uint32_t>(chars_33.size())};}) );
   CHECK_ASSERT( "x's size must be equal to y's", ([&]() {sysio::g1_point_view{chars_32.data(), static_cast<uint32_t>(chars_32.size()), chars_33.data(), static_cast<uint32_t>(chars_33.size())};}) );

   CHECK_EQUAL( (sysio::g1_point_view{chars_64}.size), 32 );

   CHECK_ASSERT( "point size must match", ([&]() {sysio::g1_point_view{chars_65};}) );
   CHECK_ASSERT( "point size must match", ([&]() {sysio::g1_point_view{chars_32};}) );
SYSIO_TEST_END

SYSIO_TEST_BEGIN(g2_point_test)
   std::vector<char> chars_1(1), chars_64(64), chars_65(65), chars_128(128), chars_129(129);

   CHECK_EQUAL( (sysio::g2_point{chars_64, chars_64}.serialized().size()), 128 );
   CHECK_ASSERT( "point size must match", ([&]() {sysio::g2_point{chars_1, chars_1};}) );
   CHECK_ASSERT( "point size must match", ([&]() {sysio::g2_point{chars_65, chars_65};}) );
   CHECK_ASSERT( "x's size must be equal to y's", ([&]() {sysio::g2_point{chars_64, chars_65};}) );

   CHECK_EQUAL( (sysio::g2_point_view{chars_64.data(), static_cast<uint32_t>(chars_64.size()), chars_64.data(), static_cast<uint32_t>(chars_64.size())}.size), 64 );

   CHECK_ASSERT( "point size must match", ([&]() {sysio::g2_point_view{chars_1.data(), static_cast<uint32_t>(chars_1.size()), chars_1.data(), static_cast<uint32_t>(chars_1.size())};}) );
   CHECK_ASSERT( "point size must match", ([&]() {sysio::g2_point_view{chars_65.data(), static_cast<uint32_t>(chars_65.size()), chars_65.data(), static_cast<uint32_t>(chars_65.size())};}) );
   CHECK_ASSERT( "x's size must be equal to y's", ([&]() {sysio::g2_point_view{chars_64.data(), static_cast<uint32_t>(chars_64.size()), chars_65.data(), static_cast<uint32_t>(chars_65.size())};}) );

   CHECK_EQUAL( (sysio::g2_point_view{chars_128}.size), 64 );

   CHECK_ASSERT( "point size must match", ([&]() {sysio::g2_point_view{chars_129};}) );
   CHECK_ASSERT( "point size must match", ([&]() {sysio::g2_point_view{chars_64};}) );
SYSIO_TEST_END

SYSIO_TEST_BEGIN(bigint_test)
   std::vector<char> chars_128(128), chars_256(256);

   CHECK_EQUAL( (sysio::bigint{chars_128}.size()), 128 );
   CHECK_EQUAL( (sysio::bigint{chars_256}.size()), 256 );
SYSIO_TEST_END

// Exercises bls_pop_verify / bls_signature_verify end to end against stubbed host
// intrinsics (set_intrinsic): helper -> ::bls_pairing -> the native intrinsic
// table. Two contracts are pinned.
//
// The operand spans the native trampoline forwards. Both helpers pair two points,
// so the host must see 2*96 bytes of G1 against 2*192 bytes of G2. The trampoline
// used to pass the G1 span for both operands, which any real host rejects on size.
//
// The return-code contract. bls_pairing leaves res untouched when it rejects an
// operand, so a non-zero result must short-circuit rather than fall through to
// comparing the buffer -- which is what made the trampoline bug invisible.
SYSIO_TEST_BEGIN(bls_verify_pairing_contract_test)
   // g2_fromMessage hashes the input into a G2 point through these three before the
   // pairing. Their outputs are irrelevant here; they only have to be reachable.
   intrinsics::set_intrinsic<intrinsics::bls_fp_mod>(
      []( const char*, uint32_t, char*, uint32_t ) {} );
   intrinsics::set_intrinsic<intrinsics::bls_g2_map>(
      []( const char*, uint32_t, char*, uint32_t ) -> int32_t { return 0; } );
   intrinsics::set_intrinsic<intrinsics::bls_g2_add>(
      []( const char*, uint32_t, const char*, uint32_t, char*, uint32_t ) -> int32_t { return 0; } );

   // Distinctive, distinct fill so the operands can be told apart by content. Lengths
   // alone would not pin the defect: forwarding the G1 pointer with the G2 length
   // satisfies every length assertion while handing the host a 384-byte span over a
   // 192-byte object.
   sysio::bls_g1 pubkey{};
   sysio::bls_g2 proof{};
   pubkey.fill( '\xa5' );
   proof.fill( '\x5c' );

   constexpr uint32_t g1_size = static_cast<uint32_t>( std::tuple_size<sysio::bls_g1>::value );
   constexpr uint32_t g2_size = static_cast<uint32_t>( std::tuple_size<sysio::bls_g2>::value );
   constexpr uint32_t expected_g1_len = 2 * g1_size;
   constexpr uint32_t expected_g2_len = 2 * g2_size;

   uint32_t g1_len = 0;
   uint32_t g2_len = 0;
   uint32_t pairs  = 0;
   bool     g1_carries_pubkey = false;   // second G1 point is the public key
   bool     g2_carries_proof  = false;   // first G2 point is the signature proof

   // --- success: the host reports GT_ONE, so both helpers must verify ---
   intrinsics::set_intrinsic<intrinsics::bls_pairing>(
      [&]( const char* g1, uint32_t g1l, const char* g2, uint32_t g2l, char* res, uint32_t res_len ) -> int32_t {
         g1_len = g1l;
         g2_len = g2l;
         pairs  = g1l / g1_size; // the host derives the pair count from the G1 span
         g1_carries_pubkey = g1 != nullptr && g1l == expected_g1_len
                             && std::memcmp( g1 + g1_size, pubkey.data(), g1_size ) == 0;
         g2_carries_proof  = g2 != nullptr && g2l == expected_g2_len
                             && std::memcmp( g2, proof.data(), g2_size ) == 0;
         if ( res != nullptr && res_len >= sysio::detail::GT_ONE.size() )
            std::memcpy( res, sysio::detail::GT_ONE.data(), sysio::detail::GT_ONE.size() );
         return 0;
      } );

   CHECK_EQUAL( sysio::bls_pop_verify( pubkey, proof ), true )
   CHECK_EQUAL( pairs, 2u )
   CHECK_EQUAL( g1_len, expected_g1_len )
   CHECK_EQUAL( g2_len, expected_g2_len )
   CHECK_EQUAL( g1_carries_pubkey, true )
   CHECK_EQUAL( g2_carries_proof, true )

   g1_len = g2_len = pairs = 0;
   g1_carries_pubkey = g2_carries_proof = false;
   CHECK_EQUAL( sysio::bls_signature_verify( pubkey, proof, "message" ), true )
   CHECK_EQUAL( pairs, 2u )
   CHECK_EQUAL( g1_len, expected_g1_len )
   CHECK_EQUAL( g2_len, expected_g2_len )
   CHECK_EQUAL( g1_carries_pubkey, true )
   CHECK_EQUAL( g2_carries_proof, true )

   // --- failure: the host rejects an operand. It deliberately writes a result that
   // WOULD compare equal, so these only pass if the return code is actually read.
   intrinsics::set_intrinsic<intrinsics::bls_pairing>(
      []( const char*, uint32_t, const char*, uint32_t, char* res, uint32_t res_len ) -> int32_t {
         if ( res != nullptr && res_len >= sysio::detail::GT_ONE.size() )
            std::memcpy( res, sysio::detail::GT_ONE.data(), sysio::detail::GT_ONE.size() );
         return -1;
      } );

   CHECK_EQUAL( sysio::bls_pop_verify( pubkey, proof ), false )
   CHECK_EQUAL( sysio::bls_signature_verify( pubkey, proof, "message" ), false )

   // --- the all-zero key, the point at infinity, is refused without a pairing.
   bool paired = false;
   intrinsics::set_intrinsic<intrinsics::bls_pairing>(
      [&]( const char*, uint32_t, const char*, uint32_t, char* res, uint32_t ) -> int32_t {
         paired = true;
         std::memcpy( res, sysio::detail::GT_ONE.data(), sysio::detail::GT_ONE.size() );
         return 0;
      } );
   CHECK_EQUAL( sysio::bls_pop_verify( sysio::bls_g1{}, proof ), false )
   CHECK_EQUAL( sysio::bls_signature_verify( sysio::bls_g1{}, proof, "message" ), false )
   CHECK_EQUAL( paired, false )
SYSIO_TEST_END

// The BLS weighted sums pass no point count: the host derives it from the spans, which must cover `num` points
// and scalars exactly. num == 0 fails the action without a host call.
SYSIO_TEST_BEGIN(bls_weighted_sum_spans_test)
   constexpr uint32_t num = 3;
   sysio::bls_g1 g1_points[num]{};
   sysio::bls_g2 g2_points[num]{};
   sysio::bls_scalar scalars[num]{};
   sysio::bls_g1 g1_res{};
   sysio::bls_g2 g2_res{};
   uint32_t calls = 0;
   intrinsics::set_intrinsic<intrinsics::bls_g1_weighted_sum>(
      [&]( const char* points, uint32_t points_len, const char* sc, uint32_t sc_len, char* res, uint32_t res_len ) -> int32_t {
         CHECK_EQUAL( points == g1_points[0].data(), true )
         CHECK_EQUAL( points_len, num * sizeof(sysio::bls_g1) )
         CHECK_EQUAL( sc == scalars[0].data(), true )
         CHECK_EQUAL( sc_len, num * sizeof(sysio::bls_scalar) )
         CHECK_EQUAL( res == g1_res.data(), true )
         CHECK_EQUAL( res_len, sizeof(sysio::bls_g1) )
         ++calls;
         return -1;
      } );
   intrinsics::set_intrinsic<intrinsics::bls_g2_weighted_sum>(
      [&]( const char* points, uint32_t points_len, const char* sc, uint32_t sc_len, char* res, uint32_t res_len ) -> int32_t {
         CHECK_EQUAL( points == g2_points[0].data(), true )
         CHECK_EQUAL( points_len, num * sizeof(sysio::bls_g2) )
         CHECK_EQUAL( sc == scalars[0].data(), true )
         CHECK_EQUAL( sc_len, num * sizeof(sysio::bls_scalar) )
         CHECK_EQUAL( res == g2_res.data(), true )
         CHECK_EQUAL( res_len, sizeof(sysio::bls_g2) )
         ++calls;
         return 0;
      } );
   CHECK_EQUAL( sysio::bls_g1_weighted_sum( g1_points, scalars, num, g1_res ), -1 )
   CHECK_EQUAL( sysio::bls_g2_weighted_sum( g2_points, scalars, num, g2_res ), 0 )
   CHECK_EQUAL( calls, 2u )
   CHECK_ASSERT( "bls_g1_weighted_sum: no points",
                 [&]() { sysio::bls_g1_weighted_sum( g1_points, scalars, 0, g1_res ); } );
   CHECK_ASSERT( "bls_g2_weighted_sum: no points",
                 [&]() { sysio::bls_g2_weighted_sum( g2_points, scalars, 0, g2_res ); } );
   CHECK_ASSERT( "bls_pairing: no points", [&]() { sysio::bls_gt gt{}; sysio::bls_pairing( g1_points, g2_points, 0, gt ); } );
   CHECK_EQUAL( calls, 2u )
SYSIO_TEST_END

// k1_recover_uncompressed hands k1_recover the digest first, then a K1 signature as it is, and returns the key the host
// writes.
SYSIO_TEST_BEGIN(k1_recover_uncompressed_test)
   sysio::ecc_signature raw{};
   raw[0] = 27; // v
   raw[1] = 'r';
   const sysio::signature         sig{ std::in_place_index<0>, raw };
   const std::array<uint8_t, 32>  digest_bytes{ 0xd1 };
   const sysio::checksum256       digest{ digest_bytes };
   intrinsics::set_intrinsic<intrinsics::k1_recover>(
      [&]( const char* dig, uint32_t dig_len, const char* s, uint32_t s_len, char* p, uint32_t p_len ) -> int32_t {
         CHECK_EQUAL( dig_len, 32u )
         CHECK_EQUAL( static_cast<uint8_t>(dig[0]), 0xd1 )
         CHECK_EQUAL( s_len, 65u )
         CHECK_EQUAL( s[0], 27 )
         CHECK_EQUAL( s[1], 'r' )
         CHECK_EQUAL( p_len, 65u )
         p[0] = 0x04;
         return 0;
      } );
   const std::array<char, 65> pub = sysio::k1_recover_uncompressed( sig, digest );
   CHECK_EQUAL( pub[0], 0x04 )
SYSIO_TEST_END

// For an EM signature, k1_recover_uncompressed recovers over the EIP-191 hash of "WIRE message", a line feed and the
// digest's lowercase hex, and hands k1_recover the signature with its recovery byte first.
SYSIO_TEST_BEGIN(k1_recover_uncompressed_em_test)
   sysio::ecc_signature raw{};
   raw[0]  = 'r';
   raw[32] = 's';
   raw[64] = 28; // v
   const sysio::signature         sig{ std::in_place_index<3>, raw };
   const std::array<uint8_t, 32>  digest_bytes{ 0xd1, 0x0f };
   const sysio::checksum256       digest{ digest_bytes };
   const std::string signed_text  = "WIRE message\nd10f" + std::string( 60, '0' );
   const std::string wallet_bytes = "\x19" "Ethereum Signed Message:\n77" + signed_text;
   CHECK_EQUAL( signed_text.size(), 77u )
   intrinsics::set_intrinsic<intrinsics::sha3>(
      [&]( const char* data, uint32_t data_len, char* hash, uint32_t hash_len, bool keccak ) {
         CHECK_EQUAL( std::string( data, data_len ), wallet_bytes )
         CHECK_EQUAL( hash_len, 32u )
         CHECK_EQUAL( keccak, true )
         std::memset( hash, 0xe1, hash_len );
      } );
   intrinsics::set_intrinsic<intrinsics::k1_recover>(
      [&]( const char* dig, uint32_t dig_len, const char* s, uint32_t s_len, char* p, uint32_t p_len ) -> int32_t {
         CHECK_EQUAL( dig_len, 32u )
         CHECK_EQUAL( static_cast<uint8_t>(dig[0]), 0xe1 )
         CHECK_EQUAL( static_cast<uint8_t>(dig[31]), 0xe1 )
         CHECK_EQUAL( s_len, 65u )
         CHECK_EQUAL( s[0], 28 )
         CHECK_EQUAL( s[1], 'r' )
         CHECK_EQUAL( s[33], 's' )
         CHECK_EQUAL( p_len, 65u )
         p[0] = 0x04;
         return 0;
      } );
   const std::array<char, 65> pub = sysio::k1_recover_uncompressed( sig, digest );
   CHECK_EQUAL( pub[0], 0x04 )
SYSIO_TEST_END

// Argument order and return values of the crypto extension wrappers after the pre-launch ABI change: k1_recover takes
// the digest first, alt_bn128_pair returns the host's 0 / 1 / -1 unchanged, blake2_f and blake2b_256 return nothing.
SYSIO_TEST_BEGIN(crypto_ext_wrapper_order_test)
   const std::array<char, 32> digest{ 'd' };
   const std::array<char, 65> sig{ 's' };
   std::array<char, 65> pub{};
   intrinsics::set_intrinsic<intrinsics::k1_recover>(
      [&]( const char* dig, uint32_t dig_len, const char* s, uint32_t s_len, char* p, uint32_t p_len ) -> int32_t {
         CHECK_EQUAL( dig == digest.data(), true )
         CHECK_EQUAL( dig_len, digest.size() )
         CHECK_EQUAL( s == sig.data(), true )
         CHECK_EQUAL( s_len, sig.size() )
         CHECK_EQUAL( p == pub.data(), true )
         CHECK_EQUAL( p_len, pub.size() )
         return 0;
      } );
   CHECK_EQUAL( sysio::k1_recover( digest.data(), digest.size(), sig.data(), sig.size(), pub.data(), pub.size() ), 0 )

   for ( int32_t host_result : { 0, 1, -1 } ) {
      intrinsics::set_intrinsic<intrinsics::alt_bn128_pair>(
         [host_result]( const char*, uint32_t ) -> int32_t { return host_result; } );
      const char pairs[192] = {};
      CHECK_EQUAL( sysio::alt_bn128_pair( pairs, sizeof(pairs) ), host_result )
   }

   bool hashed = false;
   intrinsics::set_intrinsic<intrinsics::blake2b_256>(
      [&]( const char*, uint32_t, char* hash, uint32_t hash_len ) {
         CHECK_EQUAL( hash_len, 32u )
         std::memset( hash, 0x2b, hash_len );
         hashed = true;
      } );
   std::array<char, 32> hash{};
   static_assert( std::is_void_v<decltype( sysio::blake2b_256( nullptr, 0, nullptr, 0 ) )> );
   sysio::blake2b_256( "x", 1, hash.data(), hash.size() );
   CHECK_EQUAL( hashed, true )
   CHECK_EQUAL( hash[31], '\x2b' )

   bool compressed = false;
   intrinsics::set_intrinsic<intrinsics::blake2_f>(
      [&]( uint32_t rounds, const char*, uint32_t state_len, const char*, uint32_t msg_len, const char*, uint32_t t0_len,
           const char*, uint32_t t1_len, bool final, char*, uint32_t out_len ) {
         CHECK_EQUAL( rounds, 12u )
         CHECK_EQUAL( state_len, 64u )
         CHECK_EQUAL( msg_len, 128u )
         CHECK_EQUAL( t0_len, 8u )
         CHECK_EQUAL( t1_len, 8u )
         CHECK_EQUAL( final, true )
         CHECK_EQUAL( out_len, 64u )
         compressed = true;
      } );
   std::vector<char> result( sysio::blake2f_result_size );
   static_assert( std::is_void_v<decltype( sysio::blake2_f( 0, {}, {}, {}, {}, false, result ) )> );
   sysio::blake2_f( 12, std::vector<char>( 64 ), std::vector<char>( 128 ), std::vector<char>( 8 ), std::vector<char>( 8 ),
                    true, result );
   CHECK_EQUAL( compressed, true )

   static_assert( std::is_void_v<decltype( sysio::bls_fp_mod( std::declval<const sysio::bls_s&>(),
                                                              std::declval<sysio::bls_fp&>() ) )> );
SYSIO_TEST_END

int main(int argc, char* argv[]) {
   bool verbose = false;
   if( argc >= 2 && std::strcmp( argv[1], "-v" ) == 0 ) {
      verbose = true;
   }
   silence_output(!verbose);

   SYSIO_TEST(ec_point_test)
   SYSIO_TEST(g1_point_test)
   SYSIO_TEST(g2_point_test)
   SYSIO_TEST(bigint_test)
   SYSIO_TEST(bls_verify_pairing_contract_test)
   SYSIO_TEST(bls_weighted_sum_spans_test)
   SYSIO_TEST(crypto_ext_wrapper_order_test)
   SYSIO_TEST(k1_recover_uncompressed_test)
   SYSIO_TEST(k1_recover_uncompressed_em_test)

   return has_failed();
}
