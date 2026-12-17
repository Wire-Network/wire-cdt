#pragma once
#include "types.h"
#ifdef __cplusplus
extern "C" {
#endif

/**
 *  @addtogroup crypto Crypto
 *  @brief BLS12-381 host functions
 *  @{
 *
 *  Points are affine little-endian: a G1 point is 96 bytes, a G2 point 192, a scalar 32, an Fp element 48, a
 *  pairing result (Fp12) 576. Every size is exact; any other size fails the action. A call that can meet invalid
 *  input (a point not on the curve, an element not in the field) returns -1 for it and 0 on success; `res` is written
 *  only on success.
 *
 *  All zeros are the point at infinity, which is a valid point. Only `bls_pairing` checks that points are in the
 *  r-order subgroup; the additions and weighted sums take any point on the curve.
 *
 *  An output buffer may not overlap any other argument: the action fails with "pointers not allowed to alias". Inputs
 *  may overlap each other, and address 0 is an ordinary address.
 */

/// G1 point addition: `res = op1 + op2`. 96/96/96 bytes.
__attribute__((sysio_wasm_import))
int32_t bls_g1_add(const char* op1, uint32_t op1_len, const char* op2, uint32_t op2_len, char* res, uint32_t res_len);

/// G2 point addition: `res = op1 + op2`. 192/192/192 bytes.
__attribute__((sysio_wasm_import))
int32_t bls_g2_add(const char* op1, uint32_t op1_len, const char* op2, uint32_t op2_len, char* res, uint32_t res_len);

/**
 *  G1 weighted sum: `res = sum(points[i] * scalars[i])`.
 *
 *  The point count is `n = points_len / 96`; `n` must be at least 1, `points_len` exactly `n * 96`, `scalars_len`
 *  exactly `n * 32` and `res_len` 96, else the action fails.
 */
__attribute__((sysio_wasm_import))
int32_t bls_g1_weighted_sum(const char* points, uint32_t points_len, const char* scalars, uint32_t scalars_len,
                            char* res, uint32_t res_len);

/**
 *  G2 weighted sum: `res = sum(points[i] * scalars[i])`.
 *
 *  The point count is `n = points_len / 192`; `n` must be at least 1, `points_len` exactly `n * 192`,
 *  `scalars_len` exactly `n * 32` and `res_len` 192, else the action fails.
 */
__attribute__((sysio_wasm_import))
int32_t bls_g2_weighted_sum(const char* points, uint32_t points_len, const char* scalars, uint32_t scalars_len,
                            char* res, uint32_t res_len);

/**
 *  Pairing: `res = prod(e(g1_points[i], g2_points[i]))`.
 *
 *  The pair count is `n = g1_points_len / 96`; `n` must be at least 1, `g1_points_len` exactly `n * 96`,
 *  `g2_points_len` exactly `n * 192` and `res_len` 576, else the action fails. A point outside the r-order subgroup is
 *  invalid.
 */
__attribute__((sysio_wasm_import))
int32_t bls_pairing(const char* g1_points, uint32_t g1_points_len, const char* g2_points, uint32_t g2_points_len,
                    char* res, uint32_t res_len);

/// Maps an Fp element (48 bytes) to a G1 point (96 bytes).
__attribute__((sysio_wasm_import))
int32_t bls_g1_map(const char* e, uint32_t e_len, char* res, uint32_t res_len);

/// Maps an Fp2 element (96 bytes) to a G2 point (192 bytes).
__attribute__((sysio_wasm_import))
int32_t bls_g2_map(const char* e, uint32_t e_len, char* res, uint32_t res_len);

/// Reduces a 64-byte little-endian integer modulo the field prime into a 48-byte Fp element. Cannot fail on input.
__attribute__((sysio_wasm_import))
void bls_fp_mod(const char* s, uint32_t s_len, char* res, uint32_t res_len);

/// Fp multiplication: `res = op1 * op2`. 48/48/48 bytes.
__attribute__((sysio_wasm_import))
int32_t bls_fp_mul(const char* op1, uint32_t op1_len, const char* op2, uint32_t op2_len, char* res, uint32_t res_len);

/// Fp exponentiation: `res = base ^ exp`. 48-byte base, 64-byte exponent, 48-byte result.
__attribute__((sysio_wasm_import))
int32_t bls_fp_exp(const char* base, uint32_t base_len, const char* exp, uint32_t exp_len, char* res, uint32_t res_len);

/// @}

#ifdef __cplusplus
}
#endif

