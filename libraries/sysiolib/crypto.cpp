/**
 *  @file
 *  @copyright defined in eos/LICENSE
 */
#include "core/sysio/crypto.hpp"
#include "core/sysio/datastream.hpp"
#include "core/sysio/check.hpp"

#include <cstring>
#include <optional>

extern "C" {
   __attribute__((sysio_wasm_import))
   void assert_sha256( const char* data, uint32_t length, const char* hash, uint32_t hash_len );

   __attribute__((sysio_wasm_import))
   void assert_sha1( const char* data, uint32_t length, const char* hash, uint32_t hash_len );

   __attribute__((sysio_wasm_import))
   void assert_sha512( const char* data, uint32_t length, const char* hash, uint32_t hash_len );

   __attribute__((sysio_wasm_import))
   void assert_ripemd160( const char* data, uint32_t length, const char* hash, uint32_t hash_len );

   __attribute__((sysio_wasm_import))
   void sha256( const char* data, uint32_t length, char* hash, uint32_t hash_len );

   __attribute__((sysio_wasm_import))
   void sha1( const char* data, uint32_t length, char* hash, uint32_t hash_len );

   __attribute__((sysio_wasm_import))
   void sha512( const char* data, uint32_t length, char* hash, uint32_t hash_len );

   __attribute__((sysio_wasm_import))
   void ripemd160( const char* data, uint32_t length, char* hash, uint32_t hash_len );

   __attribute__((sysio_wasm_import))
   int32_t recover_key( const char* digest, uint32_t digest_len, const char* sig, uint32_t siglen,
                        char* pub, uint32_t publen );

   __attribute__((sysio_wasm_import))
   void assert_recover_key( const char* digest, uint32_t digest_len, const char* sig, uint32_t siglen,
                            const char* pub, uint32_t publen );
}

namespace {
   /// Calls a hash intrinsic `void(data, length, hash, hash_len)` and returns its digest as `Checksum`, whose size
   /// is the `hash_len` the intrinsic requires.
   template <typename Checksum, typename HashFn>
   Checksum host_hash( HashFn hash_fn, const char* data, uint32_t length ) {
      decltype( std::declval<const Checksum&>().extract_as_byte_array() ) digest;
      hash_fn( data, length, reinterpret_cast<char*>( digest.data() ), digest.size() );
      return Checksum( digest );
   }

   /// Calls an assert-hash intrinsic `void(data, length, hash, hash_len)` with the bytes of `hash`.
   template <size_t Size, typename AssertFn>
   void host_assert_hash( AssertFn assert_fn, const char* data, uint32_t length, const sysio::fixed_bytes<Size>& hash ) {
      const std::array<uint8_t, Size> hash_data = hash.extract_as_byte_array();
      assert_fn( data, length, reinterpret_cast<const char*>( hash_data.data() ), Size );
   }
}

namespace sysio {

   void assert_sha256( const char* data, uint32_t length, const sysio::checksum256& hash ) {
      host_assert_hash( ::assert_sha256, data, length, hash );
   }

   void assert_sha1( const char* data, uint32_t length, const sysio::checksum160& hash ) {
      host_assert_hash( ::assert_sha1, data, length, hash );
   }

   void assert_sha512( const char* data, uint32_t length, const sysio::checksum512& hash ) {
      host_assert_hash( ::assert_sha512, data, length, hash );
   }

   void assert_ripemd160( const char* data, uint32_t length, const sysio::checksum160& hash ) {
      host_assert_hash( ::assert_ripemd160, data, length, hash );
   }

   sysio::checksum256 sha256( const char* data, uint32_t length ) {
      return host_hash<sysio::checksum256>( ::sha256, data, length );
   }

   sysio::checksum160 sha1( const char* data, uint32_t length ) {
      return host_hash<sysio::checksum160>( ::sha1, data, length );
   }

   sysio::checksum512 sha512( const char* data, uint32_t length ) {
      return host_hash<sysio::checksum512>( ::sha512, data, length );
   }

   sysio::checksum160 ripemd160( const char* data, uint32_t length ) {
      return host_hash<sysio::checksum160>( ::ripemd160, data, length );
   }

   namespace {
      /// Shared raw signature-recovery path. Returns the recovered public key,
      /// or std::nullopt when the host signals a contract-observable failure
      /// via a negative return code (bad / empty / truncated signature,
      /// unactivated or unknown signature variant, or recovery-math failure).
      /// The host returns the packed key's full size and copies as much as
      /// fits, so a key larger than the optimistic stack buffer takes a second
      /// call with a buffer of that size. One implementation shared by
      /// recover_key (which aborts on failure) and try_recover_key (which
      /// surfaces it to the caller).
      std::optional<sysio::public_key>
      recover_key_impl( const sysio::checksum256& digest, const sysio::signature& sig ) {
         const auto digest_data = digest.extract_as_byte_array();
         const char* digest_bytes = reinterpret_cast<const char*>( digest_data.data() );

         auto sig_data = sysio::pack(sig);

         char optimistic_pubkey_data[256];
         // `::recover_key` returns the packed key's full size on success, or
         // a negative code on a contract-observable failure. Capturing it as
         // signed first is essential -- assigning the -1 sentinel straight
         // into a size_t yields SIZE_MAX and walks the large-buffer path with
         // a bogus length.
         int32_t rc = ::recover_key( digest_bytes, digest_data.size(),
                                     sig_data.data(), sig_data.size(),
                                     optimistic_pubkey_data, sizeof(optimistic_pubkey_data) );
         if ( rc < 0 )
            return std::nullopt;

         size_t pubkey_size = static_cast<size_t>(rc);
         sysio::public_key pubkey;
         if ( pubkey_size <= sizeof(optimistic_pubkey_data) ) {
            sysio::datastream<const char*> pubkey_ds( optimistic_pubkey_data, pubkey_size );
            pubkey_ds >> pubkey;
         } else {
            constexpr static size_t max_stack_buffer_size = 512;
            void* pubkey_data = (max_stack_buffer_size < pubkey_size) ? malloc(pubkey_size) : alloca(pubkey_size);
            // malloc can fail; alloca cannot return null. A failed allocation
            // is an environment failure (not a bad-signature condition), so it
            // aborts rather than masquerading as an unrecoverable signature.
            sysio::check( pubkey_data != nullptr, "recover_key: public-key buffer allocation failed" );

            int32_t refill_rc = ::recover_key( digest_bytes, digest_data.size(),
                                               sig_data.data(), sig_data.size(),
                                               reinterpret_cast<char*>(pubkey_data), pubkey_size );
            // The first call already succeeded, so the refill must report the
            // same size; anything else is an inconsistent host rather than a
            // contract-observable failure.
            sysio::check( refill_rc >= 0 && static_cast<size_t>(refill_rc) == pubkey_size,
                          "recover_key: inconsistent public-key size on refill" );
            sysio::datastream<const char*> pubkey_ds( reinterpret_cast<const char*>(pubkey_data), pubkey_size );
            pubkey_ds >> pubkey;

            if( max_stack_buffer_size < pubkey_size ) {
               free(pubkey_data);
            }
         }
         return pubkey;
      }
   } // namespace

   sysio::public_key recover_key( const sysio::checksum256& digest, const sysio::signature& sig ) {
      auto recovered = recover_key_impl( digest, sig );
      sysio::check( recovered.has_value(), "unable to recover public key from signature" );
      return *recovered;
   }

   std::optional<sysio::public_key> try_recover_key( const sysio::checksum256& digest, const sysio::signature& sig ) {
      return recover_key_impl( digest, sig );
   }

   void assert_recover_key( const sysio::checksum256& digest, const sysio::signature& sig, const sysio::public_key& pubkey ) {
      const auto digest_data = digest.extract_as_byte_array();

      auto sig_data = sysio::pack(sig);
      auto pubkey_data = sysio::pack(pubkey);

      ::assert_recover_key( reinterpret_cast<const char*>( digest_data.data() ), digest_data.size(),
                            sig_data.data(), sig_data.size(),
                            pubkey_data.data(), pubkey_data.size() );
   }
}
