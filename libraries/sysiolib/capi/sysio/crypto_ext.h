/**
 *  @file
 *  @copyright defined in cdt/LICENSE
 */
#pragma once
#include "types.h"
#ifdef __cplusplus
extern "C" {
#endif

/**
 *  @addtogroup crypto Crypto
 *  @brief Defines extension of %C API for calculating and checking hash which
 *  require activating crypto protocol feature
 *  @{
 *
 *  Buffer sizes the algorithm fixes are exact: any other size fails the action. A call that can meet invalid input
 *  (an invalid point, signature or key) returns -1 for it and 0 on success; a call that cannot returns void.
 *
 *  An output buffer may not overlap any other argument: the action fails with "pointers not allowed to alias". Inputs
 *  may overlap each other, and address 0 is an ordinary address.
 */

/**
 *  Hashes `data` using `sha3` and stores result in memory pointed to by hash.
 *
 *  @param data - data you want to hash
 *  @param data_len - size of data
 *  @param hash - hash result
 *  @param hash_len - size of hash result; must be 32
 *  @param keccak - true to use `keccak`, false to use the NIST variant
 */
__attribute__((sysio_wasm_import))
void sha3( const char* data, uint32_t data_len, char* hash, uint32_t hash_len, bool keccak );

/**
 *  BLAKE2 compression function "F"
 *  https://eips.ethereum.org/EIPS/eip-152
 *
 *  @param rounds - the number of rounds
 *  @param state - state vector
 *  @param state_len - size of state vector; must be 64
 *  @param msg - message block vector
 *  @param msg_len - size of message block vector; must be 128
 *  @param t0_offset - offset counters
 *  @param t0_len - size of t0_offset; must be 8
 *  @param t1_offset - offset counters
 *  @param t1_len - size of t1_offset; must be 8
 *  @param final - final block flag
 *  @param result - the result of the compression
 *  @param result_len - size of result; must be 64
 */
__attribute__((sysio_wasm_import))
void blake2_f( uint32_t rounds, const char* state, uint32_t state_len, const char* msg, uint32_t msg_len,
               const char* t0_offset, uint32_t t0_len, const char* t1_offset, uint32_t t1_len, bool final,
               char* result, uint32_t result_len );

/**
 *  BLAKE2b-256 hash function.
 *
 *  @param data - data to hash
 *  @param data_len - size of data
 *  @param hash - output buffer
 *  @param hash_len - size of output buffer; must be 32
 */
__attribute__((sysio_wasm_import))
void blake2b_256( const char* data, uint32_t data_len, char* hash, uint32_t hash_len );

/**
 * Calculates the uncompressed public key used for a given signature on a given digest.
 *
 * @param dig - digest of the message that was signed.
 * @param dig_len - size of digest; must be 32
 * @param sig - signature: the recovery byte (27 to 34, where 31 to 34 mean the same as 27 to 30), then r and s, 32
 *              big-endian bytes each
 * @param sig_len - size of signature; must be 65
 * @param pub - public key result
 * @param pub_len - size of public key result; must be 65
 * @return -1 if the key cannot be recovered, 0 otherwise.
 */
__attribute__((sysio_wasm_import))
int32_t k1_recover( const char* dig, uint32_t dig_len, const char* sig, uint32_t sig_len, char* pub, uint32_t pub_len );

/**
 * Verify one standard Ed25519 signature over unchanged bytes, without hex encoding or prehashing.
 *
 * @param msg Message bytes; correctly signed empty messages are supported.
 * @param msg_len Message length in bytes; a length above the chain's `max_ed25519_message_size` fails the action.
 * @param sig Exactly 64 signature bytes, without an embedded public key.
 * @param sig_len Signature length in bytes; must be 64.
 * @param pub Exactly 32 public-key bytes.
 * @param pub_len Public-key length in bytes; must be 32.
 * @return 0 on success, -1 for an invalid signature or key.
 * @note Requires env.ed25519_verify on the chain.
 *       Deadline/resource exhaustion and invalid WASM memory still abort the transaction.
 *       Validator membership, uniqueness, quorum, and replay checks remain caller responsibilities.
 */
__attribute__((sysio_wasm_import))
int32_t ed25519_verify( const char* msg, uint32_t msg_len, const char* sig, uint32_t sig_len,
                        const char* pub, uint32_t pub_len );

/**
 *  Addition operation on the elliptic curve `alt_bn128`
 *
 *  @param op1 - operand 1
 *  @param op1_len - size of operand 1; must be 64
 *  @param op2 - operand 2
 *  @param op2_len - size of operand 2; must be 64
 *  @param result - result of the addition operation
 *  @param result_len - size of result; must be 64
 *  @return -1 for an invalid point, otherwise 0
 */
__attribute__((sysio_wasm_import))
int32_t alt_bn128_add( const char* op1, uint32_t op1_len, const char* op2, uint32_t op2_len, char* result, uint32_t result_len);

/**
 *  Scalar multiplication operation on the elliptic curve `alt_bn128`
 *
 *  @param g1 - G1 point
 *  @param g1_len - size of G1 point; must be 64
 *  @param scalar - scalar factor
 *  @param scalar_len - size of scalar; must be 32
 *  @param result - result of the scalar multiplication operation
 *  @param result_len - size of result; must be 64
 *  @return -1 for an invalid point, otherwise 0
 */
__attribute__((sysio_wasm_import))
int32_t alt_bn128_mul( const char* g1, uint32_t g1_len, const char* scalar, uint32_t scalar_len, char* result, uint32_t result_len);

/**
 *  Optimal-Ate pairing check elliptic curve `alt_bn128`
 *
 *  @param pairs - g1 and g2 pairs
 *  @param pairs_len - size of pairs; must be a multiple of 192
 *  @return 0 if the pairing check holds, which it does for no pairs, 1 if it does not, -1 for an invalid point
 */
__attribute__((sysio_wasm_import))
int32_t alt_bn128_pair( const char* pairs, uint32_t pairs_len);

/**
 *  Big integer modular exponentiation
 *  returns an output ( BASE^EXP ) % MOD
 *
 *  @param base - base of the exponentiation (BASE)
 *  @param base_len - size of base; above the chain's `max_mod_exp_operand_size` fails the action
 *  @param exp - exponent to raise to that power (EXP)
 *  @param exp_len - size of exp
 *  @param mod - modulus (MOD)
 *  @param mod_len - size of mod; above the chain's `max_mod_exp_operand_size` fails the action
 *  @param result - result of the modular exponentiation
 *  @param result_len - size of result; must equal mod_len
 *  @return -1 for a zero-length modulus, otherwise 0
 */
__attribute__((sysio_wasm_import))
int32_t mod_exp( const char* base, uint32_t base_len, const char* exp, uint32_t exp_len, const char* mod, uint32_t mod_len, char* result, uint32_t result_len);

#ifdef __cplusplus
}
#endif
/// @}
