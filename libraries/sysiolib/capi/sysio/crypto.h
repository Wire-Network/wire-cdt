/**
 *  @file
 *  @copyright defined in eos/LICENSE
 */
#pragma once
#include "types.h"
#ifdef __cplusplus
extern "C" {
#endif

/**
 *  @addtogroup crypto Crypto
 *  @brief Defines %C API for calculating and checking hash
 *  @{
 *
 *  Every hash buffer is a `(pointer, length)` pair whose length the algorithm fixes: 20 bytes for sha1 and
 *  ripemd160, 32 for sha256, 64 for sha512. Any other length fails the action.
 *
 *  An output buffer may not overlap any other argument: the action fails with "pointers not allowed to alias". Inputs
 *  may overlap each other, and address 0 is an ordinary address.
 */

/**
 *  Tests if the sha256 hash generated from data matches the provided hash.
 *
 *  @param data - Data you want to hash
 *  @param length - Data length
 *  @param hash - the 32-byte hash to compare to
 *  @param hash_len - size of `hash`; must be 32
 *
 *  @post Executes next statement. If the hashes differ, the action fails with "hash mismatch".
 *
 *  Example:
 *
 *  @code
 *  char hash[32];
 *  assert_sha256( data, length, hash, sizeof(hash) );
 *  // If the sha256 hash generated from data does not equal provided hash, anything below will never fire.
 *  @endcode
 */
__attribute__((sysio_wasm_import))
void assert_sha256( const char* data, uint32_t length, const char* hash, uint32_t hash_len );

/**
 *  Tests if the sha1 hash generated from data matches the provided hash.
 *
 *  @param data - Data you want to hash
 *  @param length - Data length
 *  @param hash - the 20-byte hash to compare to
 *  @param hash_len - size of `hash`; must be 20
 *
 *  @post Executes next statement. If the hashes differ, the action fails with "hash mismatch".
 */
__attribute__((sysio_wasm_import))
void assert_sha1( const char* data, uint32_t length, const char* hash, uint32_t hash_len );

/**
 *  Tests if the sha512 hash generated from data matches the provided hash.
 *
 *  @param data - Data you want to hash
 *  @param length - Data length
 *  @param hash - the 64-byte hash to compare to
 *  @param hash_len - size of `hash`; must be 64
 *
 *  @post Executes next statement. If the hashes differ, the action fails with "hash mismatch".
 */
__attribute__((sysio_wasm_import))
void assert_sha512( const char* data, uint32_t length, const char* hash, uint32_t hash_len );

/**
 *  Tests if the ripemd160 hash generated from data matches the provided hash.
 *
 *  @param data - Data you want to hash
 *  @param length - Data length
 *  @param hash - the 20-byte hash to compare to
 *  @param hash_len - size of `hash`; must be 20
 *
 *  @post Executes next statement. If the hashes differ, the action fails with "hash mismatch".
 */
__attribute__((sysio_wasm_import))
void assert_ripemd160( const char* data, uint32_t length, const char* hash, uint32_t hash_len );

/**
 *  Hashes `data` using `sha256` and stores the result in `hash`.
 *
 *  @param data - Data you want to hash
 *  @param length - Data length
 *  @param hash - output buffer for the 32-byte hash
 *  @param hash_len - size of `hash`; must be 32
 *
 *  Example:
 *
 *  @code
 *  char calc_hash[32];
 *  sha256( data, length, calc_hash, sizeof(calc_hash) );
 *  @endcode
 */
__attribute__((sysio_wasm_import))
void sha256( const char* data, uint32_t length, char* hash, uint32_t hash_len );

/**
 *  Hashes `data` using `sha1` and stores the result in `hash`.
 *
 *  @param data - Data you want to hash
 *  @param length - Data length
 *  @param hash - output buffer for the 20-byte hash
 *  @param hash_len - size of `hash`; must be 20
 */
__attribute__((sysio_wasm_import))
void sha1( const char* data, uint32_t length, char* hash, uint32_t hash_len );

/**
 *  Hashes `data` using `sha512` and stores the result in `hash`.
 *
 *  @param data - Data you want to hash
 *  @param length - Data length
 *  @param hash - output buffer for the 64-byte hash
 *  @param hash_len - size of `hash`; must be 64
 */
__attribute__((sysio_wasm_import))
void sha512( const char* data, uint32_t length, char* hash, uint32_t hash_len );

/**
 *  Hashes `data` using `ripemd160` and stores the result in `hash`.
 *
 *  @param data - Data you want to hash
 *  @param length - Data length
 *  @param hash - output buffer for the 20-byte hash
 *  @param hash_len - size of `hash`; must be 20
 */
__attribute__((sysio_wasm_import))
void ripemd160( const char* data, uint32_t length, char* hash, uint32_t hash_len );

/**
 *  Calculates the public key used for a given signature and digest.
 *
 *  A `publen` of 0 copies nothing and queries the size; a short `pub` receives the packed key's prefix.
 *
 *  @param digest - the 32-byte digest that was signed
 *  @param digest_len - size of `digest`; must be 32
 *  @param sig - packed signature
 *  @param siglen - Signature length
 *  @param pub - output buffer for the packed public key
 *  @param publen - size of `pub`, in bytes
 *  @return -1 if the signature is malformed or unrecoverable, otherwise the full size of the packed public key
 *
 *  @note An Ethereum (EM) or Solana (ED) signature covers the text "WIRE message", a line feed and the digest as 64
 *  lowercase hex characters. This also holds for `assert_recover_key`.
 */
__attribute__((sysio_wasm_import))
int32_t recover_key( const char* digest, uint32_t digest_len, const char* sig, uint32_t siglen,
                     char* pub, uint32_t publen );

/**
 *  Tests a given public key with the key recovered from the digest and the signature.
 *
 *  @param digest - the 32-byte digest that was signed
 *  @param digest_len - size of `digest`; must be 32
 *  @param sig - packed signature
 *  @param siglen - Signature length
 *  @param pub - packed public key
 *  @param publen - Public key length
 *
 *  @post Executes next statement. If the keys differ, the action fails.
 *
 *  Example:
 *
 *  @code
 *  assert_recover_key( digest, 32, sig, siglen, pub, publen );
 *  // If the given public key does not match with the generated key from digest and the signature, anything below will never fire.
 *  @endcode
 */
__attribute__((sysio_wasm_import))
void assert_recover_key( const char* digest, uint32_t digest_len, const char* sig, uint32_t siglen,
                         const char* pub, uint32_t publen );

#ifdef __cplusplus
}
#endif
/// @}
