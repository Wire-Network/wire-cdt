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
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>

namespace {
   /// Records an error fmt reports.
   void set_fmt_error( const char* reason );

   /// Returns from fmt to run_fmt.
   [[noreturn]] void leave_fmt();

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

// The native build has no exceptions. The exception object `x` is gone before fmt is left.
#define SYSIO_FMT_THROW( x )           \
   do {                                \
      ::set_fmt_error( ( x ).what() ); \
      ::leave_fmt();                   \
   } while ( false )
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
   constexpr std::size_t max_output_size     = 4 * 1024;
   constexpr std::size_t max_format_size     = max_output_size;
   constexpr std::size_t max_bytes_total     = max_output_size / 2; ///< all of a call's bytes arguments together
   constexpr std::size_t max_field_work      = max_output_size;  ///< see format_limit_checker::count_field
   constexpr std::size_t max_width           = 1024;             ///< of a width or a precision
   constexpr std::size_t max_args            = sysio::print_detail::max_args;

   /// Every tag, to decode a tag byte without casting an untrusted value to the enum.
   constexpr print_arg_tag all_tags[] = {
      print_arg_tag::i64,     print_arg_tag::u64,    print_arg_tag::i128,      print_arg_tag::u128,
      print_arg_tag::f32,     print_arg_tag::f64,    print_arg_tag::f128,      print_arg_tag::boolean,
      print_arg_tag::character, print_arg_tag::string, print_arg_tag::name,    print_arg_tag::bytes };

   constexpr char hex_digits[] = "0123456789abcdef";

   /// fmt's precision for `f` notation without one.
   constexpr std::size_t default_fixed_precision = 6;

   /// The largest value `{:c}` prints.
   constexpr uint64_t max_char_code = 0xff;

   /// The largest ASCII character.
   constexpr uint8_t max_ascii = 0x7f;

   /// Decimal digits before the point of a floating-point value in `f` notation, from its biased binary exponent: a
   /// finite value below 2^(e+1) has at most floor((e + 1) * log10 2) + 1 of them. None for infinity or NaN.
   constexpr std::size_t integer_digits( uint64_t biased_exponent, uint64_t max_biased_exponent, uint64_t bias ) {
      constexpr uint64_t log10_2_numerator   = 30103; // log10 2, rounded up
      constexpr uint64_t log10_2_denominator = 100000;
      if ( biased_exponent == max_biased_exponent )
         return 0;
      if ( biased_exponent < bias )
         return 1;
      return ( biased_exponent - bias + 1 ) * log10_2_numerator / log10_2_denominator + 1;
   }

   /// Digits before the point of a `float` in `f` notation; see integer_digits.
   constexpr std::size_t float_integer_digits( uint32_t bits ) {
      constexpr uint32_t mantissa_bits = 23, exponent_mask = 0xff, bias = 127;
      return integer_digits( ( bits >> mantissa_bits ) & exponent_mask, exponent_mask, bias );
   }

   /// Digits before the point of a `double` in `f` notation; see integer_digits.
   constexpr std::size_t double_integer_digits( uint64_t bits ) {
      constexpr uint64_t mantissa_bits = 52, exponent_mask = 0x7ff, bias = 1023;
      return integer_digits( ( bits >> mantissa_bits ) & exponent_mask, exponent_mask, bias );
   }

   static_assert( double_integer_digits( 0x7fefffffffffffff ) == 309 ); // the largest double
   static_assert( double_integer_digits( 0x3ff0000000000000 ) == 1 );   // 1.0
   static_assert( double_integer_digits( 0x408f380000000000 ) == 4 );   // 999.0
   static_assert( float_integer_digits( 0x7f7fffff ) == 39 );           // the largest float

   /// A `char` argument. Where `char` is unsigned, fmt quotes one above 0x7f unescaped, so `{:?}` writes those here, as
   /// `'\xNN'`, the same on every target.
   struct print_char {
      uint8_t value = 0;
   };
} // namespace

SYSIO_FMT_BEGIN_NAMESPACE
/// Formats a print_char as fmt formats a `char`. fmt quotes one above 0x7f as an escape only where `char` is signed, so
/// `{:?}` of one formats `\x01`, which fmt escapes everywhere, with the same spec, and puts the char's hex digits in
/// place of `01`.
template <>
struct formatter<::print_char> : formatter<char> {
   constexpr auto parse( parse_context<char>& ctx ) -> const char* {
      const char* begin = ctx.begin();
      const char* end   = formatter<char>::parse( ctx );
      quoted = end != begin && end[-1] == '?';
      return end;
   }

   template <typename Context>
   auto format( ::print_char c, Context& ctx ) const -> decltype( ctx.out() ) {
      if ( !quoted || c.value <= ::max_ascii )
         return formatter<char>::format( static_cast<char>( c.value ), ctx );
      constexpr char             placeholder = '\x01';
      constexpr std::string_view escape      = "\\x01'";
      memory_buffer              text;
      Context                    text_ctx( appender( text ), ctx.args(), ctx.locale() );
      formatter<char>::format( placeholder, text_ctx );
      const std::string_view written( text.data(), text.size() );
      const std::size_t      at = written.find( escape );
      if ( at != std::string_view::npos ) {
         text[at + 2] = ::hex_digits[c.value >> 4];
         text[at + 3] = ::hex_digits[c.value & 0x0f];
      }
      return std::copy( text.begin(), text.end(), ctx.out() );
   }

 private:
   bool quoted = false;
};
SYSIO_FMT_END_NAMESPACE

namespace {

   /// Bits in a byte.
   constexpr uint32_t bits_per_byte = 8;

   /// The decoded arguments of one call. Arrays rather than vectors: fmt's argument holds a 128-bit integer, which
   /// needs 16-byte alignment, and the native heap aligns to 8.
   struct arg_list {
      std::array<sysio_fmt::basic_format_arg<sysio_fmt::context>, max_args> values;
      std::array<std::optional<uint64_t>, max_args> integers; ///< what a dynamic width or precision may use
      std::array<std::string, max_args>             texts;    ///< the text of the name and bytes arguments
      std::array<std::size_t, max_args>             text_sizes = {}; ///< bytes of text, up to the output limit
      std::array<bool, max_args>                    is_float = {};
      std::array<std::size_t, max_args>             integer_digits = {}; ///< of a floating-point argument in `f` notation
      std::array<bool, max_args>                    outside_char_range = {}; ///< an integer `{:c}` refuses
      std::array<print_char, max_args>              chars;
      std::size_t                                   count = 0;

      /// Adds an argument that prints as `text`, which has to outlive the call.
      void set_text( std::string_view text ) {
         values[count]     = text;
         text_sizes[count] = std::min( text.size(), max_output_size );
      }
   };

   struct print_call;

   /// fmt's output, up to the output limit. A write past it fills the buffer and fails the call; the rest is dropped.
   class capped_buffer : public sysio_fmt::detail::buffer<char> {
    public:
      explicit capped_buffer( print_call& call ) : buffer( grow ), call( call ) { set( kept.data(), kept.size() ); }

      std::string_view text() const { return { kept.data(), full ? kept.size() : size() }; }

    private:
      /// fmt calls this when its next write does not fit. While there is room left it writes as much as fits.
      static void grow( buffer& base, std::size_t );

      print_call&                       call;
      std::array<char, max_output_size> kept;
      bool                              full = false;
      std::array<char, 256>             dropped; ///< where fmt writes once the buffer is full
   };

   /// One print_fmt call.
   struct print_call {
      arg_list      args;
      std::string   error; ///< why the call failed, empty if it did not
      capped_buffer out{ *this };
      jmp_buf       fmt_error; ///< in run_fmt

      /// Fails the call. The first reason stays: a later one is its consequence.
      void fail( std::string_view reason ) {
         if ( error.empty() )
            error = reason;
      }

      bool failed() const { return !error.empty(); }
   };

   void capped_buffer::grow( buffer& base, std::size_t ) {
      if ( base.size() < base.capacity() )
         return;
      capped_buffer& self = static_cast<capped_buffer&>( base );
      if ( !self.full ) {
         self.full = true;
         self.set( self.dropped.data(), self.dropped.size() );
         self.call.fail( sysio_fmt::format( "output above {} bytes", max_output_size ) );
         // fmt stops at the next field, which has no argument any more.
         self.call.args.values = {};
      }
      self.clear();
   }

   /// The call fmt is formatting.
   print_call* current_call = nullptr;

   void set_fmt_error( const char* reason ) { current_call->fail( reason ); }

   void leave_fmt() { longjmp( current_call->fmt_error, 1 ); }

   /// Reads the packed arguments. Reading past their end fails the call, and gives zeros and empty text from then on.
   class arg_reader {
    public:
      arg_reader( std::string_view args, print_call& call ) : rest( args ), call( call ) {}

      bool done() const { return rest.empty(); }

      std::string_view read_bytes( std::size_t size ) {
         if ( rest.size() < size )
            return fail( "truncated arguments" );
         const std::string_view result = rest.substr( 0, size );
         rest.remove_prefix( size );
         return result;
      }

      uint8_t read_byte() { return read_le<uint8_t>(); }

      /// Reads a little-endian unsigned integer.
      template <typename UInt>
      UInt read_le() {
         UInt     value = 0;
         uint32_t shift = 0;
         for ( const char c : read_bytes( sizeof(UInt) ) ) {
            value |= static_cast<UInt>( static_cast<uint8_t>( c ) ) << shift;
            shift += bits_per_byte;
         }
         return value;
      }

      /// Reads a varuint32 length followed by that many bytes.
      std::string_view read_sized() {
         constexpr uint32_t max_varuint32_bytes = 5;
         uint64_t length = 0;
         for ( uint32_t i = 0;; ++i ) {
            if ( i == max_varuint32_bytes )
               return fail( "argument length is not a varuint32" );
            const uint8_t byte = read_byte();
            length |= static_cast<uint64_t>( byte & sysio::detail::varint::payload_mask )
                      << ( sysio::detail::varint::bits_per_byte * i );
            if ( !( byte & sysio::detail::varint::continuation_bit ) )
               break;
         }
         return read_bytes( length );
      }

    private:
      /// Fails the call and skips the rest of the arguments.
      std::string_view fail( std::string_view reason ) {
         call.fail( reason );
         return rest = {};
      }

      std::string_view rest;
      print_call&      call;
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
   void decode_args( std::string_view packed, print_call& call ) {
      arg_list&   args = call.args;
      arg_reader  reader( packed, call );
      std::size_t bytes_total = 0;
      for ( ; !reader.done(); ++args.count ) {
         if ( args.count == max_args )
            return call.fail( sysio_fmt::format( "more than {} arguments", max_args ) );
         const uint8_t                      tag_byte = reader.read_byte();
         const std::optional<print_arg_tag> tag      = to_tag( tag_byte );
         if ( !tag )
            return call.fail( sysio_fmt::format( "unknown argument tag {}", tag_byte ) );
         auto&        value = args.values[args.count];
         std::string& text  = args.texts[args.count];
         switch ( *tag ) {
            case print_arg_tag::i64: {
               const int64_t v = static_cast<int64_t>( reader.read_le<uint64_t>() );
               if ( v >= 0 )
                  args.integers[args.count] = static_cast<uint64_t>( v );
               args.outside_char_range[args.count] = v < 0 || v > static_cast<int64_t>( max_char_code );
               value = v;
               break;
            }
            case print_arg_tag::u64: {
               const uint64_t v = reader.read_le<uint64_t>();
               args.integers[args.count] = v;
               args.outside_char_range[args.count] = v > max_char_code;
               value = v;
               break;
            }
            case print_arg_tag::i128: {
               const __int128 v = static_cast<__int128>( reader.read_le<unsigned __int128>() );
               args.outside_char_range[args.count] = v < 0 || v > static_cast<__int128>( max_char_code );
               value = v;
               break;
            }
            case print_arg_tag::u128: {
               const unsigned __int128 v = reader.read_le<unsigned __int128>();
               args.outside_char_range[args.count] = v > max_char_code;
               value = v;
               break;
            }
            case print_arg_tag::f32: {
               const uint32_t bits = reader.read_le<uint32_t>();
               args.is_float[args.count]       = true;
               args.integer_digits[args.count] = float_integer_digits( bits );
               value = __builtin_bit_cast( float, bits );
               break;
            }
            case print_arg_tag::f64: {
               const uint64_t bits = reader.read_le<uint64_t>();
               args.is_float[args.count]       = true;
               args.integer_digits[args.count] = double_integer_digits( bits );
               value = __builtin_bit_cast( double, bits );
               break;
            }
            case print_arg_tag::f128: {
               // Like the chain, print the binary128 value as a double.
               const unsigned __int128 bits = reader.read_le<unsigned __int128>();
               float128_t              v;
               static_assert( sizeof(v) == sizeof(bits) );
               std::memcpy( &v, &bits, sizeof(v) );
               const float64_t as_double = f128_to_f64( v );
               args.is_float[args.count]       = true;
               args.integer_digits[args.count] = double_integer_digits( as_double.v );
               value = from_softfloat64( as_double );
               break;
            }
            case print_arg_tag::boolean: {
               const uint8_t v = reader.read_byte();
               if ( v > 1 )
                  return call.fail( sysio_fmt::format( "bool argument must be 0 or 1, got {}", v ) );
               value = v == 1;
               break;
            }
            case print_arg_tag::character:
               args.chars[args.count] = print_char{ reader.read_byte() };
               value = args.chars[args.count];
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
                  return call.fail( sysio_fmt::format( "bytes arguments above {} bytes in total", max_bytes_total ) );
               text = to_hex( bytes );
               args.set_text( text );
               break;
            }
         }
      }
   }

   /// Refuses a width or precision above max_width, too much work for fmt (see count_field) and `{:c}` of an integer
   /// outside [0, 255], and drops the locale flag `L`, reading the replacement fields with the std::format grammar. fmt
   /// checks the rest.
   class format_limit_checker {
    public:
      format_limit_checker( std::string_view fmt, print_call& call ) : fmt( fmt ), call( call ), args( call.args ) {}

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
               if ( peek() == '}' )
                  take();
               else
                  fail( "unmatched '}' in format string" );
            }
         }
         return std::move( checked );
      }

    private:
      static constexpr std::string_view align_chars = "<>^";
      static constexpr std::string_view sign_chars  = "+- ";
      static constexpr std::string_view type_chars  = "aAbBcdeEfFgGosxX?";

      /// Fails the call and skips the rest of the format.
      void fail( std::string_view reason ) {
         call.fail( reason );
         pos = fmt.size();
      }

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

      /// Checks a width or precision, a number or `{id}` naming an integer argument, and returns its value.
      std::size_t width_or_precision() {
         if ( peek() != '{' )
            return number();
         take();
         const std::size_t id = arg_id();
         if ( peek() != '}' ) {
            fail( "unterminated dynamic width or precision" );
            return 0;
         }
         take();
         if ( id >= args.count || !args.integers[id] || *args.integers[id] > max_width ) {
            fail( sysio_fmt::format( "dynamic width or precision must be an integer in [0, {}]", max_width ) );
            return 0;
         }
         return *args.integers[id];
      }

      /// Counts the work fmt does for a field beyond what it prints, which all fields of a call share one limit for: a
      /// field that quotes text escapes all of its argument, twice with a width or precision; a floating-point field
      /// computes the digits of its precision, and in `f` notation also those before the point, with a precision of 6
      /// when it has none.
      void count_field( std::size_t id, bool has_width, bool has_precision, std::size_t precision, char type ) {
         if ( id >= args.count )
            return;
         if ( type == '?' ) {
            field_work += args.text_sizes[id] * ( has_width || has_precision ? 2 : 1 );
         } else if ( args.is_float[id] ) {
            field_work += has_precision ? precision : 0;
            if ( type == 'f' || type == 'F' )
               field_work += args.integer_digits[id] + ( has_precision ? 0 : default_fixed_precision );
         }
         if ( field_work > max_field_work )
            fail( sysio_fmt::format( "quoted text and float digits above {} bytes in total", max_field_work ) );
      }

      /// Bytes in the UTF-8 character at the next position, from the top bits of its lead byte.
      std::size_t character_size() {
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
         return 0;
      }

      /// Checks `[arg_id][:spec]}`, after the opening brace.
      void replacement_field() {
         const std::size_t id = arg_id();
         if ( peek() == '}' ) {
            take();
            return;
         }
         if ( peek() != ':' )
            return fail( "invalid replacement field" );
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
         const bool has_width = peek() == '{' || at_digit();
         width_or_precision();
         const bool  has_precision = peek() == '.';
         std::size_t precision     = 0;
         if ( has_precision ) {
            take();
            if ( peek() != '{' && !at_digit() )
               return fail( "expected a precision after '.'" );
            precision = width_or_precision();
         }
         if ( peek() == 'L' )
            ++pos; // dropped
         const char type = at( type_chars ) ? peek() : '\0';
         count_field( id, has_width, has_precision, precision, type );
         if ( type == 'c' && id < args.count && args.outside_char_range[id] )
            return fail( sysio_fmt::format( "{{:c}} needs an integer in [0, {}]", max_char_code ) );
         if ( at( type_chars ) )
            take();
         if ( peek() != '}' )
            return fail( "unsupported format spec" );
         take();
      }

      std::string_view fmt;
      print_call&      call;
      const arg_list&  args;
      std::string      checked; ///< the part read so far, without `L` flags
      std::size_t      pos             = 0;
      std::size_t      next_automatic  = 0;
      std::size_t      field_work      = 0; ///< see count_field
   };

   /// Formats into `call.out`. fmt reports an error while it reads a field, and then leave_fmt jumps back here: at that
   /// point neither fmt nor this function holds an object that needs destroying.
   void run_fmt( print_call& call, sysio_fmt::string_view fmt ) {
      static_assert( std::is_trivially_destructible_v<sysio_fmt::detail::format_handler<>> &&
                     std::is_trivially_destructible_v<sysio_fmt::detail::dynamic_format_specs<>> &&
                     std::is_trivially_destructible_v<sysio_fmt::basic_format_arg<sysio_fmt::context>> );
      const sysio_fmt::format_args args( call.args.values.data(), static_cast<int>( call.args.count ) );
      current_call = &call;
      if ( setjmp( call.fmt_error ) == 0 )
         sysio_fmt::vformat_to( sysio_fmt::appender( call.out ), fmt, args );
      current_call = nullptr;
   }

   /// Checks and formats a call.
   void format( print_call& call, std::string_view fmt, std::string_view args ) {
      if ( fmt.size() > max_format_size )
         return call.fail( sysio_fmt::format( "format string above {} bytes", max_format_size ) );
      decode_args( args, call );
      if ( call.failed() )
         return;
      const std::string checked = format_limit_checker( fmt, call ).check();
      if ( !call.failed() )
         run_fmt( call, checked );
   }
} // namespace

namespace sysio { namespace cdt {
   std::string format_print_fmt( std::string_view fmt, std::string_view args ) {
      print_call call;
      format( call, fmt, args );
      if ( !call.failed() )
         return std::string( call.out.text() );
      // What was formatted, cut to leave room for the marker.
      const std::string marker = std::string( error_prefix ) + call.error + std::string( error_suffix );
      return std::string( call.out.text().substr( 0, max_output_size - marker.size() ) ) + marker;
   }
}} // namespace sysio::cdt
