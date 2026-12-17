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
 *  @defgroup console_c Console C API
 *  @ingroup c_api
 *  @brief Defines %C API to log/print text messages
 *  @{
 */

/**
 *  Formats the packed arguments with a `std::format` format string and prints the result to the console.
 *
 *  `args` is a sequence of packed arguments. Each is a one-byte type tag followed by its value:
 *
 *  | Tag | Value |
 *  |---|---|
 *  | 0 `i64` | 8 bytes, little-endian two's complement |
 *  | 1 `u64` | 8 bytes, little-endian |
 *  | 2 `i128` | 16 bytes, little-endian two's complement |
 *  | 3 `u128` | 16 bytes, little-endian |
 *  | 4 `f32` | 4 bytes, IEEE-754 bits, little-endian |
 *  | 5 `f64` | 8 bytes, IEEE-754 bits, little-endian |
 *  | 6 `f128` | 16 bytes, IEEE-754 binary128 bits (wasm `long double`), little-endian |
 *  | 7 `boolean` | 1 byte, 0 or 1 |
 *  | 8 `character` | 1 byte |
 *  | 9 `string` | varuint32 length, then the bytes |
 *  | 10 `name` | 8 bytes, little-endian account-name value |
 *  | 11 `bytes` | varuint32 length, then the bytes; printed as lowercase hex |
 *
 *  `{{` and `}}` in `fmt` print a single brace. To print text verbatim, pass `fmt = "{}"` and the text as one
 *  `string` argument. The host ignores the `L` (locale) flag, so output never depends on a node's locale.
 *
 *  The content never fails the action. A malformed format string, a format spec that does not fit its argument,
 *  truncated or unknown arguments, a format string above 4 KiB, more than 128 arguments, `bytes` arguments above 2 KiB
 *  in total, a width or precision above 1024, `{:c}` of an integer outside [0, 255], fields that count more than
 *  4 KiB together, or output past 4 KiB print what was formatted so far followed by a `<print_fmt error: REASON>`
 *  marker, 4 KiB together. A field that quotes text counts its argument, up to 4 KiB, and twice with a width or
 *  precision. A floating-point field counts its precision; in `f` or `F` notation it also counts its digits before the
 *  point, and 6 without a precision. With console output off the host skips the formatting entirely.
 *
 *  C++ contracts should use `sysio::print_fmt` (`<sysio/print.hpp>`), which checks the format string against its
 *  arguments at compile time and packs them.
 *
 *  @param fmt - the format string
 *  @param fmt_len - size of `fmt`, in bytes
 *  @param args - the packed arguments
 *  @param args_len - size of `args`, in bytes
 */
__attribute__((sysio_wasm_import))
void print_fmt( const char* fmt, uint32_t fmt_len, const char* args, uint32_t args_len );

#ifdef __cplusplus
}
#endif
/// @}
