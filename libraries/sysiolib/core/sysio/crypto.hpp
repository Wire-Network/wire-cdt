/**
 *  @file
 *  @copyright defined in eos/LICENSE
 */
#pragma once

#include "fixed_bytes.hpp"
#include "varint.hpp"
#include "serialize.hpp"

#include <array>
#include <compare>
#include <cstddef>
#include <cstring>
#include <functional>
#include <memory>
#include <optional>
#include <string_view>

namespace sysio {

   /**
    *  @defgroup public_key Public Key Type
    *  @ingroup core
    *  @ingroup types
    *  @brief Specifies public key type
    */

   /**
    *  SYSIO ECC public key data
    *
    *  Fixed size representation of a K1, R1, or EM (Ethereum secp256k1)
    *  compressed public key.
    *
    *  The element type is unsigned (`uint8_t`) on purpose: the chain orders
    *  authority keys with an unsigned byte comparison (`fc::crypto`'s
    *  `less_comparator` uses `std::memcmp`). `std::array`'s `operator<` is a
    *  lexicographical compare over its element type, so a signed `char` element
    *  would order any key byte >= 0x80 as negative and disagree with the chain
    *  for ~25% of key pairs -- a contract that sorts such keys into an authority
    *  would then have `updateauth` reject it as unsorted. `uint8_t` keeps the
    *  contract-side ordering identical to the chain's (and consistent with
    *  `ed_public_key`/`bls_public_key`, which already use unsigned bytes).
    *  The on-wire serialization is unchanged -- 33 raw bytes either way.
    *
    *  @ingroup public_key
    */
   using ecc_public_key = std::array<uint8_t, 33>;

   /**
    *  SYSIO WebAuthN public key
    *
    *  @ingroup public_key
    */
   struct webauthn_public_key {
      /**
       * Enumeration of the various results of a Test of User Presence
       * @see https://w3c.github.io/webauthn/#test-of-user-presence
       */
      enum class user_presence_t : uint8_t {
         USER_PRESENCE_NONE,
         USER_PRESENCE_PRESENT,
         USER_PRESENCE_VERIFIED
      };

      /**
       * The ECC key material
       */
      ecc_public_key     key;

      /**
       * expected result of the test of user presence for a valid signature
       * @see https://w3c.github.io/webauthn/#test-of-user-presence
       */
      user_presence_t    user_presence;

      /**
       * the Relying Party Identifier for WebAuthN
       * @see https://w3c.github.io/webauthn/#relying-party-identifier
       */
      std::string        rpid;

      /// @cond OPERATORS

      friend bool operator == ( const webauthn_public_key& a, const webauthn_public_key& b ) {
         return std::tie(a.key,a.user_presence,a.rpid) == std::tie(b.key,b.user_presence,b.rpid);
      }
      friend bool operator != ( const webauthn_public_key& a, const webauthn_public_key& b ) {
         return std::tie(a.key,a.user_presence,a.rpid) != std::tie(b.key,b.user_presence,b.rpid);
      }
      friend bool operator < ( const webauthn_public_key& a, const webauthn_public_key& b ) {
         return std::tie(a.key,a.user_presence,a.rpid) < std::tie(b.key,b.user_presence,b.rpid);
      }
      friend bool operator <= ( const webauthn_public_key& a, const webauthn_public_key& b ) {
         return std::tie(a.key,a.user_presence,a.rpid) <= std::tie(b.key,b.user_presence,b.rpid);
      }
      friend bool operator > ( const webauthn_public_key& a, const webauthn_public_key& b ) {
         return std::tie(a.key,a.user_presence,a.rpid) > std::tie(b.key,b.user_presence,b.rpid);
      }
      friend bool operator >= ( const webauthn_public_key& a, const webauthn_public_key& b ) {
         return std::tie(a.key,a.user_presence,a.rpid) >= std::tie(b.key,b.user_presence,b.rpid);
      }

      /// @cond
   };

   /**
    * SYSIO ED public key data
    * 
    * Fixed size representation of a ED25519 public key
    * 
    * @ingroup public_key
    */
   using ed_public_key = std::array<uint8_t, 32>;

   /**
    *  Shared, nullable storage for `Size` bytes that compares by value
    *
    *  Extends `std::shared_ptr<std::array<uint8_t, Size>>` and keeps its interface. Equality and ordering look at the
    *  bytes, never the pointer: holders of the same bytes are equal wherever they were allocated, and non-null holders
    *  order by an unsigned byte comparison (`std::memcmp`), the order the chain gives the same values. A null holder
    *  equals another null holder and orders before every non-null one. `std::hash` hashes the bytes. Copies share the
    *  bytes; deserializing into a holder gives it new storage.
    *
    *  The operators are hidden friends taking the base type. `std::variant`, `std::set` and `std::less` reach them by
    *  argument-dependent lookup, a comparison with a plain `std::shared_ptr` of the same array also goes by value,
    *  and a comparison with `nullptr` stays the standard null test.
    *
    *  @tparam Size - Number of bytes held
    */
   template<std::size_t Size>
   struct shared_bytes : std::shared_ptr<std::array<uint8_t, Size>> {
      /// The `std::shared_ptr` this extends
      using base_type = std::shared_ptr<std::array<uint8_t, Size>>;

      using base_type::base_type;

      /// Constructs a null holder
      shared_bytes() noexcept = default;

      /// Shares the storage `ptr` owns, or holds null when `ptr` is null
      shared_bytes( base_type ptr ) noexcept : base_type( std::move( ptr ) ) {}

      /// @cond OPERATORS

      friend bool operator==( const base_type& a, const base_type& b ) {
         if ( !a || !b ) return !a && !b;
         return *a == *b;
      }

      friend std::strong_ordering operator<=>( const base_type& a, const base_type& b ) {
         if ( !a || !b ) return static_cast<bool>( a ) <=> static_cast<bool>( b );
         return std::memcmp( a->data(), b->data(), Size ) <=> 0;
      }

      /// @endcond
   };

} // namespace sysio

namespace std {
   /**
    *  Hashes a sysio::shared_bytes by its bytes, consistent with its `==`
    *
    *  @tparam Size - Number of bytes held
    */
   template<std::size_t Size>
   struct hash<sysio::shared_bytes<Size>> {
      /// Hash of the held bytes, or 0 for a null holder
      size_t operator()( const sysio::shared_bytes<Size>& bytes ) const noexcept {
         if ( !bytes ) return 0;
         return hash<string_view>{}( string_view( reinterpret_cast<const char*>( bytes->data() ), Size ) );
      }
   };
} // namespace std

namespace sysio {

   /// @cond IMPLEMENTATIONS

   /**
    *  Serialize a shared byte array into a stream: a presence flag, then the bytes when present
    *
    *  @param ds - The stream to write
    *  @param bytes - The value to serialize
    *  @tparam DataStream - Type of datastream buffer
    *  @tparam Size - Number of bytes held
    *  @return DataStream& - Reference to the datastream
    */
   template<typename DataStream, std::size_t Size>
   inline DataStream& operator<<(DataStream& ds, const std::shared_ptr<std::array<uint8_t, Size>>& bytes) {
      ds << !!bytes;
      if (!!bytes) ds << *bytes;
      return ds;
   }

   /**
    *  Deserialize a shared byte array from a stream
    *
    *  Reads a present payload in full, then gives the holder new storage holding it: copies that shared the previous
    *  storage keep their bytes, and a failed read leaves the holder unchanged.
    *
    *  @param ds - The stream to read
    *  @param bytes - The destination for deserialized value
    *  @tparam DataStream - Type of datastream buffer
    *  @tparam Size - Number of bytes held
    *  @return DataStream& - Reference to the datastream
    */
   template<typename DataStream, std::size_t Size>
   inline DataStream& operator>>(DataStream& ds, std::shared_ptr<std::array<uint8_t, Size>>& bytes) {
      bool b;
      ds >> b;
      if (b) {
         std::array<uint8_t, Size> data;
         ds >> data;
         bytes = std::make_shared<std::array<uint8_t, Size>>(data);
      } else {
         bytes = nullptr;
      }
      return ds;
   }

   /**
    *  Serialize a sysio::shared_bytes: forwards to the `std::shared_ptr` overload, which the generic class serializer
    *  would otherwise outrank
    *
    *  @param ds - The stream to write
    *  @param bytes - The value to serialize
    *  @tparam DataStream - Type of datastream buffer
    *  @tparam Size - Number of bytes held
    *  @return DataStream& - Reference to the datastream
    */
   template<typename DataStream, std::size_t Size>
   inline DataStream& operator<<(DataStream& ds, const sysio::shared_bytes<Size>& bytes) {
      return ds << static_cast<const typename sysio::shared_bytes<Size>::base_type&>(bytes);
   }

   /**
    *  Deserialize a sysio::shared_bytes: forwards to the `std::shared_ptr` overload, which the generic class
    *  deserializer would otherwise outrank
    *
    *  @param ds - The stream to read
    *  @param bytes - The destination for deserialized value
    *  @tparam DataStream - Type of datastream buffer
    *  @tparam Size - Number of bytes held
    *  @return DataStream& - Reference to the datastream
    */
   template<typename DataStream, std::size_t Size>
   inline DataStream& operator>>(DataStream& ds, sysio::shared_bytes<Size>& bytes) {
      return ds >> static_cast<typename sysio::shared_bytes<Size>::base_type&>(bytes);
   }

   /// @endcond

   /**
    * SYSIO BLS public key data
    *
    * Representation of a BLS public key, compared by value (see sysio::shared_bytes)
    *
    * @ingroup public_key
    */
   using bls_public_key = shared_bytes<96>;

   /**
    *  SYSIO Public Key
    *
    *  A public key is a variant of
    *   0 : a ECC K1 public key
    *   1 : a ECC R1 public key
    *   2 : a WebAuthN public key
    *   3 : a ECC EM public key
    *   4 : a ED25519 public key
    *   5 : a BLS public key
    *
    *  @ingroup public_key
    */
   using public_key = std::variant<ecc_public_key, ecc_public_key, webauthn_public_key, ecc_public_key, ed_public_key, bls_public_key>;


   /// @cond IMPLEMENTATIONS

   /**
    *  Serialize an sysio::webauthn_public_key into a stream
    *
    *  @ingroup public_key
    *  @param ds - The stream to write
    *  @param pubkey - The value to serialize
    *  @tparam DataStream - Type of datastream buffer
    *  @return DataStream& - Reference to the datastream
    */
   template<typename DataStream>
   inline DataStream& operator<<(DataStream& ds, const sysio::webauthn_public_key& pubkey) {
      ds << pubkey.key << pubkey.user_presence << pubkey.rpid;
      return ds;
   }

   /**
    *  Deserialize an sysio::webauthn_public_key from a stream
    *
    *  @ingroup public_key
    *  @param ds - The stream to read
    *  @param pubkey - The destination for deserialized value
    *  @tparam DataStream - Type of datastream buffer
    *  @return DataStream& - Reference to the datastream
    */
   template<typename DataStream>
   inline DataStream& operator>>(DataStream& ds, sysio::webauthn_public_key& pubkey) {
      ds >> pubkey.key >> pubkey.user_presence >> pubkey.rpid;
      return ds;
   }

   /// @endcond

   /**
    *  @defgroup signature Signature
    *  @ingroup core
    *  @ingroup types
    *  @brief Specifies signature type
    */

   /**
    *  SYSIO ECC signature data
    *
    *  Fixed size representation of either a K1 or R1 ECC compact signature

    *  @ingroup signature
    */
   using ecc_signature = std::array<char, 65>;

   /**
    *  SYSIO WebAuthN signature
    *
    *  @ingroup signature
    */
   struct webauthn_signature {
      /**
       * The ECC signature data
       */
      ecc_signature                     compact_signature;

      /**
       * The Encoded Authenticator Data returned from WebAuthN ceremony
       * @see https://w3c.github.io/webauthn/#sctn-authenticator-data
       */
      std::vector<uint8_t>              auth_data;

      /**
       * the JSON encoded Collected Client Data from a WebAuthN ceremony
       * @see https://w3c.github.io/webauthn/#dictdef-collectedclientdata
       */
      std::string                       client_json;

      /// @cond OPERATORS

      friend bool operator == ( const webauthn_signature& a, const webauthn_signature& b ) {
         return std::tie(a.compact_signature,a.auth_data,a.client_json) == std::tie(b.compact_signature,b.auth_data,b.client_json);
      }
      friend bool operator != ( const webauthn_signature& a, const webauthn_signature& b ) {
         return std::tie(a.compact_signature,a.auth_data,a.client_json) != std::tie(b.compact_signature,b.auth_data,b.client_json);
      }

      /// @cond
   };

   /**
    * SYSIO ED signature data
    *
    * Fixed size representation of a ED25519 signature (96 bytes = 32 pubkey + 64 sig)
    * The public key is embedded at [0..31], the signature at [32..95].
    *
    * @ingroup signature
    */
   using ed_signature = std::array<uint8_t, 96>;

   /**
    * SYSIO BLS signature data
    *
    * Representation of a BLS signature in crypto signature variant, compared by value (see sysio::shared_bytes)
    *
    * @ingroup signature
    */
   using bls_signature = shared_bytes<192>;

   /**
    *  SYSIO Signature
    *
    *  A signature is a variant of
    *   0 : a ECC K1 signature
    *   1 : a ECC R1 signatre
    *   2 : a WebAuthN signature (requires the host chain to activate the WEBAUTHN_KEY consensus upgrade)
    *   3 : a ECC EM signature
    *   4 : a ED25519 signature
    *   5 : a BLS signature
    *
    *  @ingroup signature
    */
   using signature = std::variant<ecc_signature, ecc_signature, webauthn_signature, ecc_signature, ed_signature, bls_signature>;

   /// @cond IMPLEMENTATIONS

   /**
    *  Serialize an sysio::webauthn_signature into a stream
    *
    *  @param ds - The stream to write
    *  @param sig - The value to serialize
    *  @tparam DataStream - Type of datastream buffer
    *  @return DataStream& - Reference to the datastream
    */
   template<typename DataStream>
   inline DataStream& operator<<(DataStream& ds, const sysio::webauthn_signature& sig) {
      ds << sig.compact_signature << sig.auth_data << sig.client_json;
      return ds;
   }

   /**
    *  Deserialize an sysio::webauthn_signature from a stream
    *
    *  @param ds - The stream to read
    *  @param sig - The destination for deserialized value
    *  @tparam DataStream - Type of datastream buffer
    *  @return DataStream& - Reference to the datastream
    */
   template<typename DataStream>
   inline DataStream& operator>>(DataStream& ds, sysio::webauthn_signature& sig) {
      ds >> sig.compact_signature >> sig.auth_data >> sig.client_json;
      return ds;
   }

   /// @endcond

   /**
    *  @defgroup crypto Crypto
    *  @ingroup core
    *  @brief Defines API for calculating and checking hashes
    */

   /**
    *  Tests if the SHA256 hash generated from data matches the provided digest.
    *
    *  @ingroup crypto
    *  @param data - Data you want to hash
    *  @param length - Data length
    *  @param hash - digest to compare to
    *  @note This method is optimized to a NO-OP when in fast evaluation mode.
    */
   void assert_sha256( const char* data, uint32_t length, const sysio::checksum256& hash );

   /**
    *  Tests if the SHA1 hash generated from data matches the provided digest.
    *
    *  @ingroup crypto
    *  @param data - Data you want to hash
    *  @param length - Data length
    *  @param hash - digest to compare to
    *  @note This method is optimized to a NO-OP when in fast evaluation mode.
    */
   void assert_sha1( const char* data, uint32_t length, const sysio::checksum160& hash );

   /**
    *  Tests if the SHA512 hash generated from data matches the provided digest.
    *
    *  @ingroup crypto
    *  @param data - Data you want to hash
    *  @param length - Data length
    *  @param hash - digest to compare to
    *  @note This method is optimized to a NO-OP when in fast evaluation mode.
    */
   void assert_sha512( const char* data, uint32_t length, const sysio::checksum512& hash );

   /**
    *  Tests if the RIPEMD160 hash generated from data matches the provided digest.
    *
    *  @ingroup crypto
    *  @param data - Data you want to hash
    *  @param length - Data length
    *  @param hash - digest to compare to
    */
   void assert_ripemd160( const char* data, uint32_t length, const sysio::checksum160& hash );

   /**
    *  Hashes `data` using SHA256.
    *
    *  @ingroup crypto
    *  @param data - Data you want to hash
    *  @param length - Data length
    *  @return sysio::checksum256 - Computed digest
    */
   sysio::checksum256 sha256( const char* data, uint32_t length );

   /**
    *  Hashes `data` using SHA1.
    *
    *  @ingroup crypto
    *
    *  @param data - Data you want to hash
    *  @param length - Data length
    *  @return sysio::checksum160 - Computed digest
    */
   sysio::checksum160 sha1( const char* data, uint32_t length );

   /**
    *  Hashes `data` using SHA512.
    *
    *  @ingroup crypto
    *  @param data - Data you want to hash
    *  @param length - Data length
    *  @return sysio::checksum512 - Computed digest
    */
   sysio::checksum512 sha512( const char* data, uint32_t length );

   /**
    *  Hashes `data` using RIPEMD160.
    *
    *  @ingroup crypto
    *  @param data - Data you want to hash
    *  @param length - Data length
    *  @return sysio::checksum160 - Computed digest
    */
   sysio::checksum160 ripemd160( const char* data, uint32_t length );

   /**
    *  Calculates the public key used for a given signature on a given digest.
    *
    *  An Ethereum (EM) or Solana (ED) signature covers the text "WIRE message", a
    *  line feed and the digest as 64 lowercase hex characters, which an Ethereum
    *  wallet signs with personal_sign and a Solana wallet with signMessage. This
    *  also holds for @ref try_recover_key and @ref assert_recover_key.
    *
    *  Aborts the transaction if the signature is malformed or cannot be
    *  recovered. Use @ref try_recover_key instead when the signature bytes
    *  are untrusted and the caller must not abort on bad input.
    *
    *  @ingroup crypto
    *  @param digest - Digest of the message that was signed
    *  @param sig - Signature
    *  @return sysio::public_key - Recovered public key
    */
   sysio::public_key recover_key( const sysio::checksum256& digest, const sysio::signature& sig );

   /**
    *  Recovers the public key for a signature over a digest without aborting
    *  the transaction on a malformed or unrecoverable signature.
    *
    *  Wraps the same host `recover_key` intrinsic as @ref recover_key, but
    *  treats the host's contract-observable failure code (bad / empty /
    *  truncated signature, unactivated or unknown signature variant, or
    *  recovery-math failure) as a recoverable result. Intended for callers
    *  that accept untrusted, user-submitted signatures and must not halt the
    *  transaction on bad input (for example consensus inline-action
    *  handlers).
    *
    *  @ingroup crypto
    *  @param digest - Digest of the message that was signed
    *  @param sig - Signature
    *  @return the recovered public key, or `std::nullopt` if the signature
    *          could not be recovered
    *
    *  @note The non-throwing guarantee requires a host whose `recover_key`
    *        intrinsic returns a negative code on failure rather than
    *        aborting. The host's subjective WebAuthn variable-size guard is
    *        deliberately not maskable: it rejects the transaction before the
    *        contract observes anything.
    */
   std::optional<sysio::public_key> try_recover_key( const sysio::checksum256& digest, const sysio::signature& sig );

   /**
    *  Tests a given public key with the recovered public key from digest and signature.
    *
    *  @ingroup crypto
    *  @param digest - Digest of the message that was signed
    *  @param sig - Signature
    *  @param pubkey - Public key
    */
   void assert_recover_key( const sysio::checksum256& digest, const sysio::signature& sig, const sysio::public_key& pubkey );
}
