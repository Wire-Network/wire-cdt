/**
 *  @file
 *  @copyright defined in eos/LICENSE
 */
#pragma once

#include "check.hpp"
#include "serialize.hpp"
#include "varint.hpp"

// The CDT's own copy of fmt's compile-time format check, see fmt/README.md. Its names are all its own, so a contract
// can use another fmt beside it.
#define SYSIO_FMT_USE_LOCALE 0
#include "fmt/base.h"

#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

// sysio::print_fmt depends on fmt rejecting a bad format string at compile time. fmt does that only with consteval:
// a pre-C++20 build, or an fmt update that loses the local patch described in fmt/README.md, would turn
// the check off and let a malformed format reach the chain. Fail the build instead.
static_assert(SYSIO_FMT_USE_CONSTEVAL,
              "sysio/print.hpp needs fmt's compile-time format check (consteval): build with C++20 or later, and use "
              "the CDT's patched fmt/base.h");

namespace sysio {
   namespace internal_use_do_not_use {
      extern "C" {
         /// Formats the packed arguments with a std::format format string and prints the result to the console.
         __attribute__((sysio_wasm_import))
         void print_fmt( const char* fmt, uint32_t fmt_len, const char* args, uint32_t args_len );
      }
   }

   /**
    *  @defgroup console Console
    *  @ingroup core
    *  @brief Defines C++ wrappers to log/print text messages
    *
    *  @details `print_fmt` formats like `std::format`: the format string is checked against the argument types at
    *  compile time, the arguments are packed into a compact binary form, and the host formats them in one call. The
    *  contract carries no formatting code.
    *
    *  `print` concatenates its arguments, as it always has, also in one host call when every argument is a
    *  `print_fmt` argument.
    *
    *  **Example:**
    *  ```
    *     print_fmt( "{} paid {} to {}, memo {:?}", from, quantity, to, memo );
    *     print( "hello world, this is a number: ", 5 );
    *  ```
    *
    *  @section override Printing your own types
    *
    *  There are three ways to make a type printable:
    *  1. implement `T::print()const`; `print(t)` calls it. It does not make `T` a `print_fmt` argument.
    *  2. implement `void print(const T&)` in `T`'s namespace; `print` with more than one argument calls it.
    *  3. make it a `print_fmt` argument that prints through a string: specialize `sysio::print_arg_traits<T>` with
    *     `static std::string convert(const T&)` and specialize `sysio_fmt::formatter<T>` as
    *     `sysio::print_string_formatter`, the way `<sysio/asset.hpp>` does for `sysio::asset`.
    */

   /**
    *  The argument type tags of the `print_fmt` wire format. Each packed argument is its tag byte followed by its
    *  value; see `<sysio/print.h>` for the value layouts.
    *
    *  @ingroup console
    */
   enum class print_arg_tag : uint8_t {
      i64       = 0,  ///< 8 bytes, little-endian two's complement
      u64       = 1,  ///< 8 bytes, little-endian
      i128      = 2,  ///< 16 bytes, little-endian two's complement
      u128      = 3,  ///< 16 bytes, little-endian
      f32       = 4,  ///< 4 bytes, IEEE-754 bits, little-endian
      f64       = 5,  ///< 8 bytes, IEEE-754 bits, little-endian
      f128      = 6,  ///< 16 bytes, IEEE-754 binary128 bits, little-endian
      boolean   = 7,  ///< 1 byte, 0 or 1
      character = 8,  ///< 1 byte
      string    = 9,  ///< varuint32 length, then the bytes
      name      = 10, ///< 8 bytes, little-endian account-name value
      bytes     = 11  ///< varuint32 length, then the bytes; printed as lowercase hex
   };

   /**
    *  Describes how a C++ type packs as a `print_fmt` argument. The primary template is empty: a type without a
    *  specialization is not a `print_fmt` argument, and passing one fails to compile.
    *
    *  A specialization is one of two kinds:
    *  - **direct:** `static constexpr print_arg_tag tag`; `static char* pack(char* out, const T&)`, which writes the
    *    value (not the tag) and returns the end; and either `static constexpr uint32_t fixed_size`, the packed value
    *    size, or `static uint64_t size(const T&)`.
    *  - **converted:** `static U convert(const T&)`, where `U` is a direct type, such as `std::string` for a type
    *    that prints through its string form.
    *
    *  Every type with a specialization also needs a `sysio_fmt::formatter`, so the compile-time check accepts it.
    *
    *  @ingroup console
    */
   template <typename T, typename Enable = void>
   struct print_arg_traits {};

   /**
    *  `sysio_fmt::formatter` for a type the host prints as a string: a `name`, `bytes`, or converted argument.
    *
    *  `parse` is the string formatter's, so the compile-time check accepts exactly the specs a string takes (fill,
    *  align, width, precision, `s` and `?`), the specs the host applies to the string it prints. `format` is
    *  declared and never defined: fmt counts a type as formattable only when `format` is callable, and a contract
    *  never formats at runtime, so an accidental runtime formatting call fails to link instead of pulling fmt's
    *  formatting code into the contract.
    *
    *  @ingroup console
    */
   struct print_string_formatter : sysio_fmt::formatter<sysio_fmt::string_view> {
      /// Declared only; see the type's documentation.
      template <typename T, typename Context>
      auto format( const T& value, Context& ctx ) const -> typename Context::iterator;
   };

   namespace print_detail {
      /// Packed arguments up to this size are built on the stack; larger ones in one reused heap buffer.
      inline constexpr std::size_t max_stack_args_size = 512;

      /// The most of a text argument packed: the chain reads one byte past its 4 KiB output limit and no more.
      inline constexpr uint32_t max_text_size = 4 * 1024 + 1;

      /// The most of a `bytes` argument packed: one byte past the chain's 2 KiB limit for the bytes of one call.
      inline constexpr uint32_t max_bytes_size = 2 * 1024 + 1;

      /// The most arguments the host formats in one call; it prints an error marker past it.
      inline constexpr std::size_t max_args = 128;

      /// Size of a packed tag.
      inline constexpr uint32_t tag_size = 1;

      /// The most of a text or bytes value one piece of a whole-value print packs: its tag, size and data fill
      /// the stack buffer.
      inline constexpr uint32_t max_piece_size = static_cast<uint32_t>( max_stack_args_size ) - tag_size -
         detail::varint::unsigned_int_size( static_cast<uint32_t>( max_stack_args_size ) );

      /// Size of a packed `f128` value.
      inline constexpr uint32_t f128_size = 16;

      /// Whether `long double` is IEEE-754 binary128, the form the `f128` tag carries. It is on wasm. On a native
      /// target it depends on the architecture.
      inline constexpr bool long_double_is_binary128 =
         std::numeric_limits<long double>::is_iec559 && std::numeric_limits<long double>::digits == 113;

      /// Bits in a byte.
      inline constexpr uint32_t bits_per_byte = 8;

      /// The wire byte of a tag. `magic_enum` is not on every contract's include path, and this header is included
      /// by every contract, so this is the one place the tag converts to its underlying value.
      constexpr char tag_byte( print_arg_tag tag ) {
         return static_cast<char>( static_cast<std::underlying_type_t<print_arg_tag>>( tag ) );
      }

      /// Writes `value` as a varuint32 (LEB128, as `sysio::unsigned_int` packs) and returns the end.
      inline char* put_varuint32( char* out, uint32_t value ) {
         do {
            uint8_t byte = value & detail::varint::payload_mask;
            value >>= detail::varint::bits_per_byte;
            if ( value != 0 )
               byte |= detail::varint::continuation_bit;
            *out++ = static_cast<char>( byte );
         } while ( value != 0 );
         return out;
      }

      /// Writes the unsigned integer `value`, up to 64 bits, little-endian and returns the end. One unaligned store:
      /// the targets are little-endian, so the value's bytes are the wire bytes. `std::memcpy` would be a host call.
      template <typename UInt>
      inline char* put_le( char* out, UInt value ) {
         static_assert( std::is_unsigned_v<UInt> && sizeof(UInt) <= sizeof(uint64_t) );
         static_assert( std::endian::native == std::endian::little );
         struct __attribute__((packed, may_alias)) unaligned { UInt value; };
         reinterpret_cast<unaligned*>( out )->value = value;
         return out + sizeof(UInt);
      }

      /// Writes a 128-bit value little-endian, low word first, and returns the end. Split into 64-bit words so no
      /// variable 128-bit shift (a compiler-builtin call on wasm) is needed.
      inline char* put_le128( char* out, unsigned __int128 value ) {
         constexpr uint32_t word_bits = sizeof(uint64_t) * bits_per_byte;
         out = put_le( out, static_cast<uint64_t>( value ) );
         return put_le( out, static_cast<uint64_t>( value >> word_bits ) );
      }

      /// Writes a varuint32 length and the bytes it counts, and returns the end.
      inline char* put_counted( char* out, const void* data, uint32_t size ) {
         out = put_varuint32( out, size );
         if ( size != 0 ) // the data of an empty value may be a null pointer
            std::memcpy( out, data, size );
         return out + size;
      }

      /// Packed size of a varuint32 length and the bytes it counts, in 64 bits so a size near 4 GiB cannot wrap.
      constexpr uint64_t counted_size( uint32_t size ) {
         return uint64_t{ detail::varint::unsigned_int_size( size ) } + size;
      }

      /// Whether a size fits the wire's 32 bits. It takes 64 bits on every target: `std::size_t` is 32 bits on wasm,
      /// and the arguments of one call can add up to more, such as one large string passed many times.
      constexpr bool fits_wire_size( uint64_t size ) { return size <= std::numeric_limits<uint32_t>::max(); }

      /// Narrows a size to the wire's 32 bits, or aborts.
      inline uint32_t to_wire_size( uint64_t size ) {
         sysio::check( fits_wire_size( size ), "print_fmt: arguments are larger than 4 GiB" );
         return static_cast<uint32_t>( size );
      }

      /// The size of a value packed with at most `limit` of its `size` bytes.
      constexpr uint32_t packed_part( std::size_t size, uint32_t limit ) {
         return size < limit ? static_cast<uint32_t>( size ) : limit;
      }

      /// A buffer of at least `size` bytes for the arguments of one call, reused by every call: the default
      /// allocator never releases memory, so one buffer per call would grow the heap with every large print.
      inline char* reusable_args_buffer( uint32_t size ) {
         static char*    buffer   = nullptr;
         static uint32_t capacity = 0;
         if ( size > capacity ) {
            std::free( buffer );
            buffer = static_cast<char*>( std::malloc( size ) );
            sysio::check( buffer != nullptr, "print_fmt: argument buffer allocation failed" );
            capacity = size;
         }
         return buffer;
      }

      /// A character type: never packed as an integer.
      template <typename T>
      inline constexpr bool is_character_v = std::is_same_v<T, char> || std::is_same_v<T, wchar_t> ||
                                             std::is_same_v<T, char8_t> || std::is_same_v<T, char16_t> ||
                                             std::is_same_v<T, char32_t>;

      /// An integer the `i64` / `u64` tags carry: up to 64 bits, not a character type, not `bool`.
      template <typename T>
      inline constexpr bool is_small_integer_v = std::is_integral_v<T> && !is_character_v<T> &&
                                                 !std::is_same_v<T, bool> && sizeof(T) <= sizeof(uint64_t);

      /// An element type that makes a `std::span` a `bytes` argument.
      template <typename T>
      inline constexpr bool is_byte_v = std::is_same_v<std::remove_cv_t<T>, char> ||
                                        std::is_same_v<std::remove_cv_t<T>, unsigned char> ||
                                        std::is_same_v<std::remove_cv_t<T>, signed char> ||
                                        std::is_same_v<std::remove_cv_t<T>, std::byte>;

      /// The traits of an argument type, as passed.
      template <typename T>
      using traits_t = print_arg_traits<std::remove_cvref_t<T>>;

      /// A direct argument: packs itself.
      template <typename T>
      concept direct_arg = requires( const std::remove_cvref_t<T>& value, char* out ) {
         { traits_t<T>::tag } -> std::convertible_to<print_arg_tag>;
         { traits_t<T>::pack( out, value ) } -> std::same_as<char*>;
      };

      /// A direct argument whose packed size does not depend on its value.
      template <typename T>
      concept fixed_arg = direct_arg<T> && requires {
         { traits_t<T>::fixed_size } -> std::convertible_to<uint32_t>;
      };

      /// A converted argument: packs as the direct argument its traits convert it to.
      template <typename T>
      concept converted_arg = requires( const std::remove_cvref_t<T>& value ) {
         { traits_t<T>::convert( value ) } -> direct_arg;
      };

      /// A `print_fmt` argument of either kind.
      template <typename T>
      concept print_arg = direct_arg<T> || converted_arg<T>;

      /// Packed size of a direct argument's value.
      template <direct_arg T>
      inline uint64_t value_size( const T& value ) {
         if constexpr ( fixed_arg<T> )
            return traits_t<T>::fixed_size;
         else
            return traits_t<T>::size( value );
      }

      /// Writes a direct argument's tag and value and returns the end.
      template <direct_arg T>
      inline char* pack_arg( char* out, const T& value ) {
         *out++ = tag_byte( traits_t<T>::tag );
         return traits_t<T>::pack( out, value );
      }

      /// The value a `print_fmt` argument packs as: itself, or what its traits convert it to.
      template <print_arg T>
      inline decltype(auto) to_direct( const T& value ) {
         if constexpr ( direct_arg<T> )
            return ( value );
         else
            return traits_t<T>::convert( value );
      }

      /// Makes the host call for a checked format string and direct arguments.
      template <direct_arg... Values>
      inline void print_packed( sysio_fmt::string_view format, const Values&... values ) {
         const uint32_t format_size = to_wire_size( format.size() );
         if constexpr ( sizeof...(Values) == 0 ) {
            internal_use_do_not_use::print_fmt( format.data(), format_size, nullptr, 0 );
         } else if constexpr ( ( fixed_arg<Values> && ... ) ) {
            constexpr uint32_t args_size = ( ( tag_size + traits_t<Values>::fixed_size ) + ... );
            char args[args_size];
            char* out = args;
            ( ( out = pack_arg( out, values ) ), ... );
            internal_use_do_not_use::print_fmt( format.data(), format_size, args, args_size );
         } else {
            const uint64_t total = ( ( uint64_t{ tag_size } + value_size( values ) ) + ... );
            const uint32_t args_size = to_wire_size( total );
            char stack_args[max_stack_args_size];
            char* args = args_size > max_stack_args_size ? reusable_args_buffer( args_size ) : stack_args;
            char* out  = args;
            ( ( out = pack_arg( out, values ) ), ... );
            internal_use_do_not_use::print_fmt( format.data(), format_size, args, args_size );
         }
      }

      /// A format string of `N` replacement fields, `{}` each, as a null-terminated array.
      template <std::size_t N>
      struct concat_format {
         char str[2 * N + 1] = {};

         constexpr concat_format() {
            for ( std::size_t i = 0; i < N; ++i ) {
               str[2 * i]     = '{';
               str[2 * i + 1] = '}';
            }
         }
      };

      /// The `concat_format` of `N` fields, built at compile time.
      template <std::size_t N>
      inline constexpr concat_format<N> concat_format_v{};

      /// Always false; delays a `static_assert` until a template is instantiated.
      template <typename T>
      inline constexpr bool dependent_false_v = false;
   } // namespace print_detail

   /// True when `T` (any reference or cv qualification aside) is a `print_fmt` argument.
   template <typename T>
   inline constexpr bool is_print_arg_v = print_detail::print_arg<T>;

   /// Signed integers up to 64 bits pack as `i64`.
   template <typename T>
   struct print_arg_traits<T, std::enable_if_t<print_detail::is_small_integer_v<T> && std::is_signed_v<T>>> {
      static constexpr print_arg_tag tag        = print_arg_tag::i64;
      static constexpr uint32_t      fixed_size = sizeof(int64_t);
      static char* pack( char* out, T value ) {
         return print_detail::put_le( out, static_cast<uint64_t>( static_cast<int64_t>( value ) ) );
      }
   };

   /// Unsigned integers up to 64 bits pack as `u64`.
   template <typename T>
   struct print_arg_traits<T, std::enable_if_t<print_detail::is_small_integer_v<T> && std::is_unsigned_v<T>>> {
      static constexpr print_arg_tag tag        = print_arg_tag::u64;
      static constexpr uint32_t      fixed_size = sizeof(uint64_t);
      static char* pack( char* out, T value ) { return print_detail::put_le( out, static_cast<uint64_t>( value ) ); }
   };

   /// `__int128` packs as `i128`.
   template <>
   struct print_arg_traits<__int128> {
      static constexpr print_arg_tag tag        = print_arg_tag::i128;
      static constexpr uint32_t      fixed_size = sizeof(__int128);
      static char* pack( char* out, __int128 value ) {
         return print_detail::put_le128( out, static_cast<unsigned __int128>( value ) );
      }
   };

   /// `unsigned __int128` packs as `u128`.
   template <>
   struct print_arg_traits<unsigned __int128> {
      static constexpr print_arg_tag tag        = print_arg_tag::u128;
      static constexpr uint32_t      fixed_size = sizeof(unsigned __int128);
      static char* pack( char* out, unsigned __int128 value ) { return print_detail::put_le128( out, value ); }
   };

   /// `float` packs as `f32`.
   template <>
   struct print_arg_traits<float> {
      static constexpr print_arg_tag tag        = print_arg_tag::f32;
      static constexpr uint32_t      fixed_size = sizeof(uint32_t);
      static char* pack( char* out, float value ) {
         return print_detail::put_le( out, __builtin_bit_cast( uint32_t, value ) );
      }
   };

   /// `double` packs as `f64`.
   template <>
   struct print_arg_traits<double> {
      static constexpr print_arg_tag tag        = print_arg_tag::f64;
      static constexpr uint32_t      fixed_size = sizeof(uint64_t);
      static char* pack( char* out, double value ) {
         return print_detail::put_le( out, __builtin_bit_cast( uint64_t, value ) );
      }
   };

   /// `long double` packs as `f128` where it is IEEE-754 binary128, as on wasm. A native target with another format
   /// packs it as a `double`, which is what the chain prints an `f128` as.
   template <>
   struct print_arg_traits<long double> {
      static constexpr bool          binary128  = print_detail::long_double_is_binary128;
      static constexpr print_arg_tag tag        = binary128 ? print_arg_tag::f128 : print_arg_tag::f64;
      static constexpr uint32_t      fixed_size = binary128 ? print_detail::f128_size : sizeof(uint64_t);
      static char* pack( char* out, long double value ) {
         if constexpr ( binary128 ) {
            static_assert( !binary128 || sizeof(value) == print_detail::f128_size );
            std::memcpy( out, &value, sizeof(value) );
            return out + sizeof(value);
         } else {
            return print_arg_traits<double>::pack( out, static_cast<double>( value ) );
         }
      }
   };

   /// `bool` packs as `boolean`.
   template <>
   struct print_arg_traits<bool> {
      static constexpr print_arg_tag tag        = print_arg_tag::boolean;
      static constexpr uint32_t      fixed_size = 1;
      static char* pack( char* out, bool value ) {
         *out = value ? 1 : 0;
         return out + 1;
      }
   };

   /// `char` packs as `character`.
   template <>
   struct print_arg_traits<char> {
      static constexpr print_arg_tag tag        = print_arg_tag::character;
      static constexpr uint32_t      fixed_size = 1;
      static char* pack( char* out, char value ) {
         *out = value;
         return out + 1;
      }
   };

   /// `std::string_view` packs as `string`, at most `print_detail::max_text_size` of it.
   template <>
   struct print_arg_traits<std::string_view> {
      static constexpr print_arg_tag tag = print_arg_tag::string;
      static uint64_t size( std::string_view value ) {
         return print_detail::counted_size( print_detail::packed_part( value.size(), print_detail::max_text_size ) );
      }
      static char* pack( char* out, std::string_view value ) {
         return print_detail::put_counted( out, value.data(),
                                           print_detail::packed_part( value.size(), print_detail::max_text_size ) );
      }
   };

   /// `std::string` packs as `string`.
   template <>
   struct print_arg_traits<std::string> {
      static constexpr print_arg_tag tag = print_arg_tag::string;
      static uint64_t size( const std::string& value ) {
         return print_arg_traits<std::string_view>::size( value );
      }
      static char* pack( char* out, const std::string& value ) {
         return print_arg_traits<std::string_view>::pack( out, value );
      }
   };

   /// A null-terminated `const char*` packs as `string`; a null pointer as the empty string.
   template <>
   struct print_arg_traits<const char*> {
      static std::string_view convert( const char* value ) {
         return value != nullptr ? std::string_view( value ) : std::string_view();
      }
   };

   /// A null-terminated `char*` packs as `string`; a null pointer as the empty string.
   template <>
   struct print_arg_traits<char*> {
      static std::string_view convert( const char* value ) { return print_arg_traits<const char*>::convert( value ); }
   };

   /// A `char` array packs as `string`: up to its first null character, never past its end.
   template <std::size_t N>
   struct print_arg_traits<char[N]> {
      static std::string_view convert( const char ( &value )[N] ) {
         const void* nul = std::memchr( value, 0, N );
         return std::string_view( value, nul != nullptr ? static_cast<const char*>( nul ) - value : N );
      }
   };

   /// A span of bytes (`char`, `unsigned char`, `signed char` or `std::byte` elements) packs as `bytes`, at most
   /// `print_detail::max_bytes_size` of it.
   template <typename T, std::size_t Extent>
   struct print_arg_traits<std::span<T, Extent>, std::enable_if_t<print_detail::is_byte_v<T>>> {
      static constexpr print_arg_tag tag = print_arg_tag::bytes;
      static uint64_t size( std::span<T, Extent> value ) {
         return print_detail::counted_size( print_detail::packed_part( value.size(), print_detail::max_bytes_size ) );
      }
      static char* pack( char* out, std::span<T, Extent> value ) {
         return print_detail::put_counted( out, value.data(),
                                           print_detail::packed_part( value.size(), print_detail::max_bytes_size ) );
      }
   };

} // namespace sysio

/// fmt's compile-time check for a `std::span` of bytes: printed as a lowercase-hex string.
template <typename T, std::size_t Extent>
   requires sysio::print_detail::is_byte_v<T>
struct sysio_fmt::formatter<std::span<T, Extent>> : sysio::print_string_formatter {};

namespace sysio {
   /**
    *  Makes a `print_fmt` format string of text that is not known at compile time. Nothing checks it: for a bad format
    *  the host prints an error marker, and the action goes on.
    *
    *  @ingroup console
    *  @param format - the format string, which has to outlive the `print_fmt` call
    *
    *  Example:
    *  @code
    *  sysio::print_fmt( sysio::runtime_format( pattern ), 5 );
    *  @endcode
    */
   inline auto runtime_format( std::string_view format ) {
      return sysio_fmt::runtime( sysio_fmt::string_view( format.data(), format.size() ) );
   }

   /**
    *  Formats the arguments like `std::format` and prints the result, in one host call.
    *
    *  The format string is checked against the argument types at compile time: a malformed format string, a field
    *  without an argument, or a spec that does not fit its argument fails to compile (`runtime_format` skips the
    *  check). A format string without arguments is passed through as is, so `{{` and `}}` print a single brace. The
    *  host ignores the `L` (locale) flag.
    *
    *  A call takes at most 128 arguments and prints at most 4 KiB: longer output is cut and ends with an error marker.
    *  It prints only the marker for a format string above 4 KiB or `bytes` arguments above 2 KiB in total. The fields
    *  of a call share a limit of 4 KiB: a field that quotes text counts its argument, up to 4 KiB (`{:?}`), and twice
    *  with a width or precision (`{:.8?}`); a floating-point field counts its precision (`{:.17}` counts 17), and in
    *  `f` or `F` notation also its digits before the point, and 6 without a precision (`{:f}` of 1000.0 counts 10).
    *  Some specs compile but also print the marker: `p`, a width or precision above 1024, a dynamic one taken from a
    *  `bool`, `char` or 128-bit integer, `{:c}` of an integer outside [0, 255], and a fill that is not valid UTF-8.
    *
    *  A string argument packs at most its first 4097 bytes and a bytes argument its first 2049, one past each limit:
    *  `print`, `printl` and `printhex` print one long text or bytes value whole, in as many calls as it takes. An `f128`
    *  prints as a `double`.
    *
    *  The argument types are those `print_arg_traits` describes: integers up to 128 bits, `float`, `double`,
    *  `long double`, `bool`, `char`, strings (`std::string`, `std::string_view`, `const char*`, `char` arrays),
    *  `sysio::name`, bytes (`sysio::fixed_bytes<N>` and checksums, `std::span` of bytes, printed as lowercase hex),
    *  and the CDT types that print as strings, such as `sysio::asset` and `sysio::symbol`. Any other type fails to
    *  compile.
    *
    *  @ingroup console
    *  @param format - the format string, checked at compile time
    *  @param args - the arguments
    *
    *  Example:
    *  @code
    *  sysio::print_fmt( "{} owes {:>12} ({:#x})\n", "alice"_n, asset( 10000, symbol( "SYS", 4 ) ), 255u );
    *  @endcode
    */
   template <typename... Args>
   inline void print_fmt( sysio_fmt::format_string<Args...> format, Args&&... args ) {
      static_assert( sizeof...(Args) <= print_detail::max_args,
                     "sysio::print_fmt: the host formats at most 128 arguments in one call" );
      static_assert( ( print_detail::print_arg<Args> && ... ),
                     "sysio::print_fmt: every argument must be a print_fmt argument: an integer up to 128 bits, "
                     "float, double, long double, bool, char, a string (std::string, std::string_view, const char*, "
                     "char array), sysio::name, bytes (sysio::fixed_bytes, std::span of bytes), or a CDT type that "
                     "prints as a string (see sysio::print_arg_traits)" );
      const sysio_fmt::string_view checked = format.get();
      print_detail::print_packed( checked, print_detail::to_direct( args )... );
   }

   namespace print_detail {
      /// A scalar `print` takes by value. A bit-field cannot bind to a reference.
      template <typename T>
      concept scalar_arg = print_arg<T> && ( std::is_arithmetic_v<T> || std::is_same_v<T, __int128> ||
                                             std::is_same_v<T, unsigned __int128> );

      /// A type that prints itself through a `print()` member.
      template <typename T>
      concept member_print = requires( T&& value ) { value.print(); };

      /// The type a `print_fmt` argument packs as.
      template <print_arg T>
      using direct_t = std::remove_cvref_t<decltype( to_direct( std::declval<const std::remove_cvref_t<T>&>() ) )>;

      /// A `print_fmt` argument that packs as text.
      template <typename T>
      concept text_arg = print_arg<T> && std::convertible_to<const direct_t<T>&, std::string_view>;

      /// A span of bytes, of any extent.
      template <typename T>
      inline constexpr bool is_byte_span_v = false;
      template <typename T, std::size_t Extent>
      inline constexpr bool is_byte_span_v<std::span<T, Extent>> = is_byte_v<T>;

      /// A `print_fmt` argument that packs as a span of bytes.
      template <typename T>
      concept byte_span_arg = print_arg<T> && is_byte_span_v<direct_t<T>>;

      /// A `print_fmt` argument whose traits also give its bytes (`as_bytes`), such as a `fixed_bytes`.
      template <typename T>
      concept whole_bytes_arg = print_arg<T> && requires( const std::remove_cvref_t<T>& value ) {
         { traits_t<T>::as_bytes( value ) };
      };

      /// The bytes of a span of bytes, as unsigned chars with a dynamic extent.
      template <typename T, std::size_t Extent>
      inline std::span<const unsigned char> as_bytes_span( std::span<T, Extent> value ) {
         return { reinterpret_cast<const unsigned char*>( value.data() ), value.size_bytes() };
      }

      static_assert( tag_size + counted_size( max_piece_size ) == max_stack_args_size );

      /// Prints all of `value`, a `std::string_view` or a span of bytes, in pieces that each pack on the stack, so
      /// neither one call's 4 KiB output limit nor the cap on a packed argument cuts it.
      template <typename Sequence>
      inline void print_whole( Sequence value ) {
         while ( !value.empty() ) {
            const std::size_t piece = value.size() < max_piece_size ? value.size() : max_piece_size;
            sysio::print_fmt( "{}", Sequence( value.data(), piece ) );
            value = Sequence( value.data() + piece, value.size() - piece );
         }
      }
   } // namespace print_detail

   /// Prints a scalar, which may be a bit-field.
   template <print_detail::scalar_arg T>
   inline void print( T value ) {
      sysio::print_fmt( "{}", value );
   }

   /// Prints one value that is not a scalar: a `print_fmt` argument, or a type with a `print()` member. Text, spans of
   /// bytes and `fixed_bytes` print whole, in as many `print_fmt` calls as they need.
   template <typename T>
      requires ( !print_detail::scalar_arg<std::remove_cvref_t<T>> &&
                 ( print_detail::print_arg<T> || print_detail::member_print<T> ) )
   inline void print( T&& value ) {
      if constexpr ( print_detail::text_arg<T> )
         print_detail::print_whole<std::string_view>( print_detail::to_direct( value ) );
      else if constexpr ( print_detail::byte_span_arg<T> )
         print_detail::print_whole( print_detail::as_bytes_span( print_detail::to_direct( value ) ) );
      else if constexpr ( print_detail::whole_bytes_arg<T> ) {
         const auto bytes = print_detail::traits_t<T>::as_bytes( value );
         print_detail::print_whole( std::span<const unsigned char>( bytes.data(), bytes.size() ) );
      } else if constexpr ( print_detail::print_arg<T> )
         sysio::print_fmt( "{}", std::forward<T>( value ) );
      else
         value.print();
   }

   namespace print_detail {
      /// A type with a `print(value)` function that argument-dependent lookup finds. The single-argument
      /// `sysio::print` above never counts as one, because it takes only the types `print_one` handles first.
      template <typename T>
      concept free_print = !print_arg<T> && requires( T&& value ) { print( std::forward<T>( value ) ); };

      /// Prints one argument of a `print` call in which not every argument is a `print_fmt` argument. With both a
      /// member and a free function, a const value prints through the function and any other through the member.
      template <typename T>
      inline void print_one( T&& value ) {
         constexpr bool is_const = std::is_const_v<std::remove_reference_t<T>>;
         if constexpr ( text_arg<T> )
            print_whole<std::string_view>( to_direct( value ) );
         else if constexpr ( byte_span_arg<T> )
            print_whole( as_bytes_span( to_direct( value ) ) );
         else if constexpr ( whole_bytes_arg<T> ) {
            const auto bytes = traits_t<T>::as_bytes( value );
            print_whole( std::span<const unsigned char>( bytes.data(), bytes.size() ) );
         } else if constexpr ( print_arg<T> )
            sysio::print_fmt( "{}", std::forward<T>( value ) );
         else if constexpr ( member_print<T> && !( is_const && free_print<T> ) )
            value.print();
         else if constexpr ( free_print<T> )
            print( std::forward<T>( value ) );
         else
            static_assert( dependent_false_v<T>,
                           "sysio::print: the argument is not a print_fmt argument (see sysio::print_fmt), has no "
                           "print() member, and its namespace has no print() function that takes it" );
      }
   } // namespace print_detail

   /**
    *  Prints the arguments one after another.
    *
    *  When every argument is a `print_fmt` argument this is one `print_fmt` call with a `"{}{}..."` format string
    *  built at compile time. Otherwise each argument prints on its own: a `print_fmt` argument through `print_fmt`,
    *  any other type through its `print()` member or the `print(value)` function in its namespace.
    *
    *  Text that is known at compile time costs least in the format string: `print_fmt( "done: {}", count )` packs only
    *  `count`, where `print( "done: ", count )` also copies the text into the arguments.
    *
    *  @ingroup console
    *  @param first - the first value to print
    *  @param second - the second value to print
    *  @param rest - the other values to print
    *
    *  Example:
    *
    *  @code
    *  const char *s = "Hello World!";
    *  uint64_t unsigned_64_bit_int = 1e+18;
    *  unsigned __int128 unsigned_128_bit_int (87654323456);
    *  print(s, unsigned_64_bit_int, unsigned_128_bit_int, "abcde"_n);
    *  // Output: Hello World!100000000000000000087654323456abcde
    *  @endcode
    */
   template <typename First, typename Second, typename... Rest>
   inline void print( First&& first, Second&& second, Rest&&... rest ) {
      static_assert( 2 + sizeof...(Rest) <= print_detail::max_args,
                     "sysio::print: the host formats at most 128 arguments in one call" );
      if constexpr ( print_detail::print_arg<First> && print_detail::print_arg<Second> &&
                     ( print_detail::print_arg<Rest> && ... ) ) {
         sysio::print_fmt( print_detail::concat_format_v<2 + sizeof...(Rest)>.str, std::forward<First>( first ),
                           std::forward<Second>( second ), std::forward<Rest>( rest )... );
      } else {
         print_detail::print_one( std::forward<First>( first ) );
         print_detail::print_one( std::forward<Second>( second ) );
         ( print_detail::print_one( std::forward<Rest>( rest ) ), ... );
      }
   }

   /**
    *  Prints a block of bytes in lowercase hexadecimal, all of it, in as many `print_fmt` calls as it needs
    *
    *  @ingroup console
    *  @param ptr  - pointer to bytes of interest
    *  @param size - number of bytes to print
    */
   inline void printhex( const void* ptr, uint32_t size ) {
      print_detail::print_whole( std::span<const unsigned char>( static_cast<const unsigned char*>( ptr ), size ) );
   }

   /**
    *  Prints `len` characters of a string, all of them, in as many `print_fmt` calls as it needs
    *
    *  @ingroup console
    *  @param ptr - a string
    *  @param len - number of chars to print
    */
   inline void printl( const char* ptr, size_t len ) {
      print_detail::print_whole( std::string_view( ptr, len ) );
   }

   /**
    * Simulate C++ style streams
    *
    * @ingroup console
    */
   class iostream {};

   /// The serialization `operator<<` overloads do not take `iostream`, so `sysio::cout << value` prints any value.
   template <>
   inline constexpr bool is_console_stream_v<iostream> = true;

   /// @cond OPERATORS

   /**
    *  Overload c++ iostream
    *
    *  @tparam T - Type of the value to print
    *  @param out - Output strem
    *  @param v - The value to be printed
    *  @return iostream& - Reference to the input output stream
    *
    *  Example:
    *
    *  @code
    *  const char *s = "Hello World!";
    *  uint64_t unsigned_64_bit_int = 1e+18;
    *  unsigned __int128 unsigned_128_bit_int (87654323456);
    *  sysio::cout << s << " " << unsigned_64_bit_int << " "  << unsigned_128_bit_int << " " << "abcde"_n;
    *  // Output: Hello World! 1000000000000000000 87654323456 abcde
    *  @endcode
    */
   template<typename T>
   inline iostream& operator<<( iostream& out, const T& v ) {
      print( v );
      return out;
   }

   /// @endcond

   static iostream cout;
} // namespace sysio
