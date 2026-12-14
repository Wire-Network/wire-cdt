// The native tester's print_fmt console: decodes the packed arguments and formats them with the bundled fmt, the
// version the chain formats them with (see fmt/README.md). The checks and the markers' text follow
// interface::print_fmt in wire-sysio's libraries/chain/webassembly/console.cpp; keep the two in step. See
// sysio::cdt::format_print_fmt in native/sysio/crt.hpp.
#include <sysio/name.hpp>
#include <sysio/print.hpp>
#include "native/sysio/crt.hpp"
#include <softfloat.hpp>

#include <setjmp.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {
   /// Ends the call being formatted; its marker gives `reason`.
   [[noreturn]] void fail( std::string_view reason );

   /// Divides `value` by 10 in place and returns the remainder, in 64-bit steps. See the specializations below.
   constexpr uint32_t divide_by_ten( unsigned __int128& value ) {
      constexpr uint32_t half_bits = 32;
      constexpr uint64_t half_mask = 0xffffffff;
      constexpr uint64_t divisor   = 10;
      const uint64_t hi   = static_cast<uint64_t>( value >> ( 2 * half_bits ) );
      const uint64_t lo   = static_cast<uint64_t>( value );
      const uint64_t mid  = ( ( hi % divisor ) << half_bits ) | ( lo >> half_bits );
      const uint64_t low  = ( ( mid % divisor ) << half_bits ) | ( lo & half_mask );
      const uint64_t q_lo = ( ( mid / divisor ) << half_bits ) | ( low / divisor );
      value = ( static_cast<unsigned __int128>( hi / divisor ) << ( 2 * half_bits ) ) | q_lo;
      return static_cast<uint32_t>( low % divisor );
   }
}

// fmt's two functions that divide a 128-bit integer, specialized before fmt defines them. The division would call
// __udivti3, and librt defines that name with the wasm calling convention.
SYSIO_FMT_BEGIN_NAMESPACE
namespace detail {
   template <typename T>
   constexpr auto count_digits_fallback( T n ) -> int;

   template <>
   constexpr auto count_digits_fallback( uint128_opt n ) -> int {
      int count = 0;
      do {
         divide_by_ten( n );
         ++count;
      } while ( n != 0 );
      return count;
   }

   template <typename Char, typename UInt>
   constexpr auto do_format_decimal( Char* out, UInt value, int size ) -> Char*;

   /// Writes the digits so that they end at `out + size`, and returns where they start.
   template <>
   constexpr auto do_format_decimal( char* out, uint128_opt value, int size ) -> char* {
      char* start = out + size;
      do {
         *--start = static_cast<char>( '0' + divide_by_ten( value ) );
      } while ( value != 0 );
      return start;
   }
}
SYSIO_FMT_END_NAMESPACE

// The native build has no exceptions: an error in fmt ends the call through fail().
#define SYSIO_FMT_THROW( x ) ::fail( ( x ).what() )
#define SYSIO_FMT_USE_FLOAT128 0
#include "fmt/format.h"
#include "fmt/format-inl.h"

SYSIO_FMT_BEGIN_NAMESPACE
namespace detail {
   template auto thousands_sep_impl<char>( locale_ref ) -> thousands_sep_result<char>;
   template auto decimal_point_impl( locale_ref ) -> char;
}
SYSIO_FMT_END_NAMESPACE

namespace {
   using sysio::print_arg_tag;

   constexpr std::string_view error_prefix = "<print_fmt error: ";
   constexpr std::string_view error_suffix = ">";

   /// The chain's per-call limits.
   constexpr std::size_t max_output_size = 64 * 1024;
   constexpr std::size_t max_format_size = max_output_size;
   constexpr std::size_t max_bytes_total  = max_output_size / 2; ///< all of a call's bytes arguments together
   constexpr std::size_t max_quoted_total = max_output_size;     ///< text quoted with a precision, by field
   constexpr std::size_t max_width        = 1024;                ///< of a width or a precision
   constexpr std::size_t max_args         = sysio::print_detail::max_args;

   /// Every tag, to decode a tag byte without casting an untrusted value to the enum.
   constexpr print_arg_tag all_tags[] = {
      print_arg_tag::i64,     print_arg_tag::u64,    print_arg_tag::i128,      print_arg_tag::u128,
      print_arg_tag::f32,     print_arg_tag::f64,    print_arg_tag::f128,      print_arg_tag::boolean,
      print_arg_tag::character, print_arg_tag::string, print_arg_tag::name,    print_arg_tag::bytes };

   constexpr char hex_digits[] = "0123456789abcdef";

   /// Bits in a byte.
   constexpr uint32_t bits_per_byte = 8;

   /// Allocator for the output buffer: the first allocation past the output limit ends the call.
   struct capped_allocator {
      using value_type = char;

      char* allocate( std::size_t n ) {
         if ( n > max_output_size )
            fail( sysio_fmt::format( "output above {} bytes", max_output_size ) );
         return std::allocator<char>{}.allocate( n );
      }
      void deallocate( char* p, std::size_t n ) { std::allocator<char>{}.deallocate( p, n ); }
      std::size_t max_size() const { return max_output_size; }
      bool operator==( const capped_allocator& ) const = default;
   };

   /// The decoded arguments of one call. Arrays rather than vectors: fmt's argument holds a 128-bit integer, which
   /// needs 16-byte alignment, and the native heap aligns to 8.
   struct arg_list {
      std::array<sysio_fmt::basic_format_arg<sysio_fmt::context>, max_args> values;
      std::array<std::optional<uint64_t>, max_args> integers; ///< what a dynamic width or precision may use
      std::array<std::string, max_args>             texts;    ///< the text of the name and bytes arguments
      std::array<std::size_t, max_args>             text_sizes = {}; ///< bytes of text an argument prints as
      std::size_t                                   count = 0;

      /// Adds an argument that prints as `text`, which has to outlive the call.
      void set_text( std::string_view text ) {
         values[count]     = text;
         text_sizes[count] = text.size();
      }
   };

   /// One print_fmt call. It holds everything a failure must not lose.
   struct print_call {
      arg_list    args;
      std::string reason; ///< why the call failed, empty if it did not
      jmp_buf     on_failure;
      sysio_fmt::basic_memory_buffer<char, sysio_fmt::inline_buffer_size, capped_allocator> out;
   };

   /// The call being formatted.
   print_call* current_call = nullptr;

   /// Jumps back to format_print_fmt. As when a test's action fails, the objects in between are not destroyed: they
   /// hold nothing but memory.
   void fail( std::string_view reason ) {
      current_call->reason = reason;
      longjmp( current_call->on_failure, 1 );
   }

   /// Reads the packed arguments.
   class arg_reader {
    public:
      explicit arg_reader( std::string_view args ) : rest( args ) {}

      bool done() const { return rest.empty(); }

      std::string_view read_bytes( std::size_t size ) {
         if ( rest.size() < size )
            fail( "truncated arguments" );
         const std::string_view result = rest.substr( 0, size );
         rest.remove_prefix( size );
         return result;
      }

      uint8_t read_byte() { return static_cast<uint8_t>( read_bytes( 1 )[0] ); }

      /// Reads a little-endian unsigned integer.
      template <typename UInt>
      UInt read_le() {
         const std::string_view bytes = read_bytes( sizeof(UInt) );
         UInt value = 0;
         for ( std::size_t i = 0; i < sizeof(UInt); ++i )
            value |= static_cast<UInt>( static_cast<uint8_t>( bytes[i] ) ) << ( bits_per_byte * i );
         return value;
      }

      /// Reads a varuint32 length followed by that many bytes.
      std::string_view read_sized() {
         constexpr uint32_t max_varuint32_bytes = 5;
         uint64_t length = 0;
         for ( uint32_t i = 0;; ++i ) {
            if ( i == max_varuint32_bytes )
               fail( "argument length is not a varuint32" );
            const uint8_t byte = read_byte();
            length |= static_cast<uint64_t>( byte & sysio::detail::varint::payload_mask )
                      << ( sysio::detail::varint::bits_per_byte * i );
            if ( !( byte & sysio::detail::varint::continuation_bit ) )
               break;
         }
         return read_bytes( length );
      }

    private:
      std::string_view rest;
   };

   std::optional<print_arg_tag> to_tag( uint8_t byte ) {
      for ( const print_arg_tag tag : all_tags )
         if ( static_cast<uint8_t>( sysio::print_detail::tag_byte( tag ) ) == byte )
            return tag;
      return std::nullopt;
   }

   std::string to_hex( std::string_view bytes ) {
      std::string result;
      result.reserve( 2 * bytes.size() );
      for ( const char c : bytes ) {
         result += hex_digits[static_cast<uint8_t>( c ) >> 4];
         result += hex_digits[static_cast<uint8_t>( c ) & 0x0f];
      }
      return result;
   }

   /// Decodes the packed arguments.
   void decode_args( std::string_view packed, arg_list& args ) {
      arg_reader  reader( packed );
      std::size_t bytes_total = 0;
      for ( ; !reader.done(); ++args.count ) {
         if ( args.count == max_args )
            fail( sysio_fmt::format( "more than {} arguments", max_args ) );
         const uint8_t                      tag_byte = reader.read_byte();
         const std::optional<print_arg_tag> tag      = to_tag( tag_byte );
         if ( !tag )
            fail( sysio_fmt::format( "unknown argument tag {}", tag_byte ) );
         auto&        value = args.values[args.count];
         std::string& text  = args.texts[args.count];
         switch ( *tag ) {
            case print_arg_tag::i64: {
               const int64_t v = static_cast<int64_t>( reader.read_le<uint64_t>() );
               if ( v >= 0 )
                  args.integers[args.count] = static_cast<uint64_t>( v );
               value = v;
               break;
            }
            case print_arg_tag::u64: {
               const uint64_t v = reader.read_le<uint64_t>();
               args.integers[args.count] = v;
               value = v;
               break;
            }
            case print_arg_tag::i128:
               value = static_cast<__int128>( reader.read_le<unsigned __int128>() );
               break;
            case print_arg_tag::u128:
               value = reader.read_le<unsigned __int128>();
               break;
            case print_arg_tag::f32:
               value = __builtin_bit_cast( float, reader.read_le<uint32_t>() );
               break;
            case print_arg_tag::f64:
               value = __builtin_bit_cast( double, reader.read_le<uint64_t>() );
               break;
            case print_arg_tag::f128: {
               // Like the chain, print the binary128 value as a double.
               float128_t v;
               static_assert( sizeof(v) == sysio::print_detail::f128_size );
               std::memcpy( &v, reader.read_bytes( sizeof(v) ).data(), sizeof(v) );
               value = from_softfloat64( f128_to_f64( v ) );
               break;
            }
            case print_arg_tag::boolean: {
               const uint8_t v = reader.read_byte();
               if ( v > 1 )
                  fail( sysio_fmt::format( "bool argument must be 0 or 1, got {}", v ) );
               value = v == 1;
               break;
            }
            case print_arg_tag::character:
               value = static_cast<char>( reader.read_byte() );
               break;
            case print_arg_tag::string:
               // No more of a string than it takes to pass the output limit.
               args.set_text( reader.read_sized().substr( 0, max_output_size + 1 ) );
               break;
            case print_arg_tag::name:
               text = sysio::name( reader.read_le<uint64_t>() ).to_string();
               args.set_text( text );
               break;
            case print_arg_tag::bytes: {
               const std::string_view bytes = reader.read_sized();
               bytes_total += bytes.size();
               if ( bytes_total > max_bytes_total )
                  fail( sysio_fmt::format( "bytes arguments above {} bytes in total", max_bytes_total ) );
               text = to_hex( bytes );
               args.set_text( text );
               break;
            }
         }
      }
   }

   /// Refuses a width or precision above max_width and too much text quoted with a precision, and drops the locale flag
   /// `L`, reading the replacement fields with the std::format grammar. fmt checks the rest.
   class format_limit_checker {
    public:
      format_limit_checker( std::string_view fmt, const arg_list& args ) : fmt( fmt ), args( args ) {}

      /// Checks the format and returns it without its `L` flags.
      std::string check() {
         while ( pos < fmt.size() ) {
            const char c = take();
            if ( c == '{' ) {
               if ( peek() == '{' )
                  take();
               else
                  replacement_field();
            } else if ( c == '}' ) {
               if ( peek() != '}' )
                  fail( "unmatched '}' in format string" );
               take();
            }
         }
         return std::move( checked );
      }

    private:
      static constexpr std::string_view align_chars = "<>^";
      static constexpr std::string_view sign_chars  = "+- ";
      static constexpr std::string_view type_chars  = "aAbBcdeEfFgGosxX?";

      /// The next character, or null at the end.
      char peek( std::size_t ahead = 0 ) const { return pos + ahead < fmt.size() ? fmt[pos + ahead] : '\0'; }

      /// Whether the next character is one of `chars`.
      bool at( std::string_view chars, std::size_t ahead = 0 ) const {
         return pos + ahead < fmt.size() && chars.find( fmt[pos + ahead] ) != std::string_view::npos;
      }

      bool at_digit() const { return peek() >= '0' && peek() <= '9'; }

      /// Copies the next character to the checked format and returns it.
      char take() {
         checked += fmt[pos];
         return fmt[pos++];
      }

      /// Reads a number, refusing one above max_width: argument ids and widths both stay small.
      std::size_t number() {
         std::size_t value = 0;
         while ( at_digit() ) {
            value = value * 10 + static_cast<std::size_t>( take() - '0' );
            if ( value > max_width )
               fail( sysio_fmt::format( "width, precision or argument id above {}", max_width ) );
         }
         return value;
      }

      /// Reads an optional argument id; without one, takes the next automatic one.
      std::size_t arg_id() { return at_digit() ? number() : next_automatic++; }

      /// Checks a width or precision: a number, or `{id}` naming an integer argument.
      void width_or_precision() {
         if ( peek() != '{' ) {
            number();
            return;
         }
         take();
         const std::size_t id = arg_id();
         if ( peek() != '}' )
            fail( "unterminated dynamic width or precision" );
         take();
         if ( id >= args.count || !args.integers[id] || *args.integers[id] > max_width )
            fail( sysio_fmt::format( "dynamic width or precision must be an integer in [0, {}]", max_width ) );
      }

      /// Bytes in the UTF-8 character at the next position, from the top bits of its lead byte.
      std::size_t character_size() const {
         const uint8_t lead = static_cast<uint8_t>( fmt[pos] );
         if ( lead >> 7 == 0b0 )
            return 1;
         if ( lead >> 5 == 0b110 )
            return 2;
         if ( lead >> 4 == 0b1110 )
            return 3;
         if ( lead >> 3 == 0b11110 )
            return 4;
         fail( "invalid UTF-8 in format spec" );
      }

      /// Checks `[arg_id][:spec]}`, after the opening brace.
      void replacement_field() {
         const std::size_t id = arg_id();
         if ( peek() == '}' ) {
            take();
            return;
         }
         if ( peek() != ':' )
            fail( "invalid replacement field" );
         take();
         if ( pos < fmt.size() && peek() != '}' ) {
            const std::size_t fill_size = character_size();
            if ( at( align_chars, fill_size ) )
               for ( std::size_t i = 0; i <= fill_size; ++i )
                  take();
            else if ( at( align_chars ) )
               take();
         }
         if ( at( sign_chars ) )
            take();
         if ( peek() == '#' )
            take();
         if ( peek() == '0' )
            take();
         width_or_precision();
         const bool has_precision = peek() == '.';
         if ( has_precision ) {
            take();
            if ( peek() != '{' && !at_digit() )
               fail( "expected a precision after '.'" );
            width_or_precision();
         }
         if ( peek() == 'L' )
            ++pos; // dropped
         if ( has_precision && peek() == '?' && id < args.count ) {
            quoted_total += args.text_sizes[id];
            if ( quoted_total > max_quoted_total )
               fail( sysio_fmt::format( "text quoted with a precision above {} bytes in total", max_quoted_total ) );
         }
         if ( at( type_chars ) )
            take();
         if ( peek() != '}' )
            fail( "unsupported format spec" );
         take();
      }

      std::string_view fmt;
      const arg_list&  args;
      std::string      checked; ///< the part read so far, without `L` flags
      std::size_t      pos            = 0;
      std::size_t      next_automatic = 0;
      std::size_t      quoted_total   = 0; ///< bytes of text quoted with a precision so far, by field
   };

   /// Formats into `call.out`. Does not return if the call fails.
   void format( print_call& call, std::string_view fmt, std::string_view args ) {
      if ( fmt.size() > max_format_size )
         fail( sysio_fmt::format( "format string above {} bytes", max_format_size ) );
      decode_args( args, call.args );
      const std::string checked = format_limit_checker( fmt, call.args ).check();
      sysio_fmt::vformat_to( sysio_fmt::appender( call.out ), checked,
                             sysio_fmt::format_args( call.args.values.data(), static_cast<int>( call.args.count ) ) );
   }
} // namespace

namespace sysio { namespace cdt {
   std::string format_print_fmt( std::string_view fmt, std::string_view args ) {
      print_call call;
      current_call = &call;
      std::string marker;
      if ( setjmp( call.on_failure ) == 0 )
         format( call, fmt, args );
      else
         marker = std::string( error_prefix ) + call.reason + std::string( error_suffix );
      current_call = nullptr;
      // What was formatted, cut to leave room for the marker of a failed call.
      const std::size_t room = max_output_size - std::min( marker.size(), max_output_size );
      return std::string( call.out.data(), std::min( call.out.size(), room ) ) + marker;
   }
}} // namespace sysio::cdt
