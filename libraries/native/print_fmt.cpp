// The native tester's print_fmt console: decodes the packed arguments and formats them with a std::format subset,
// as the chain formats them with fmt. See sysio::cdt::format_print_fmt in native/sysio/crt.hpp.
#include <sysio/name.hpp>
#include <sysio/print.hpp>
#include "native/sysio/crt.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <type_traits>
#include <string>
#include <string_view>
#include <vector>

namespace {
   using sysio::print_arg_tag;

   constexpr std::string_view error_prefix = "<print_fmt error: ";
   constexpr std::string_view error_suffix = ">";

   /// The chain's per-call limits.
   constexpr std::size_t max_output_size     = 64 * 1024;
   constexpr std::size_t max_format_size     = max_output_size;
   constexpr std::size_t max_bytes_total     = 32 * 1024;   ///< all of a call's bytes arguments together
   constexpr uint32_t    max_width_precision = 1024;
   constexpr std::size_t max_args            = sysio::print_detail::max_args;

   /// Every tag, to decode a tag byte without casting an untrusted value to the enum.
   constexpr print_arg_tag all_tags[] = {
      print_arg_tag::i64,     print_arg_tag::u64,    print_arg_tag::i128,      print_arg_tag::u128,
      print_arg_tag::f32,     print_arg_tag::f64,    print_arg_tag::f128,      print_arg_tag::boolean,
      print_arg_tag::character, print_arg_tag::string, print_arg_tag::name,    print_arg_tag::bytes };

   constexpr char lower_hex_digits[] = "0123456789abcdef";
   constexpr char upper_hex_digits[] = "0123456789ABCDEF";

   /// Bits in a byte.
   constexpr uint32_t bits_per_byte = 8;

   /// The 128-bit value of two little-endian words.
   unsigned __int128 read_u128( uint64_t lo, uint64_t hi ) {
      constexpr uint32_t word_bits = sizeof(uint64_t) * bits_per_byte;
      return ( static_cast<unsigned __int128>( hi ) << word_bits ) | lo;
   }

   /// Divides `value` by `divisor` (2 to 16) in place and returns the remainder, in 64-bit steps: a native build
   /// must not divide a 128-bit integer, because the compiler would call the wasm-ABI builtins librt provides.
   uint32_t divide_small( unsigned __int128& value, uint32_t divisor ) {
      constexpr uint32_t half_bits = sizeof(uint32_t) * bits_per_byte;
      constexpr uint64_t half_mask = ( uint64_t( 1 ) << half_bits ) - 1;
      const uint64_t hi  = static_cast<uint64_t>( value >> ( 2 * half_bits ) );
      const uint64_t lo  = static_cast<uint64_t>( value );
      const uint64_t q_hi  = hi / divisor;
      uint64_t       rest  = hi % divisor;
      const uint64_t mid   = ( rest << half_bits ) | ( lo >> half_bits );
      const uint64_t q_mid = mid / divisor;
      rest                 = mid % divisor;
      const uint64_t low   = ( rest << half_bits ) | ( lo & half_mask );
      const uint64_t q_low = low / divisor;
      rest                 = low % divisor;
      value = read_u128( ( q_mid << half_bits ) | q_low, q_hi );
      return static_cast<uint32_t>( rest );
   }

   /// What a decoded argument is, for checking a format spec against it.
   enum class arg_kind { integer, floating, boolean, character, string };

   /// One decoded argument.
   struct arg {
      print_arg_tag     tag = print_arg_tag::i64;
      bool              negative = false; ///< integers: the sign
      // The integer magnitude is two words, not an `unsigned __int128`: the native heap does not promise the
      // 16-byte alignment a 128-bit member needs, and `arg`s live in a vector.
      uint64_t          magnitude_lo = 0; ///< integers: the absolute value, low word
      uint64_t          magnitude_hi = 0; ///< integers: the absolute value, high word
      double            f64 = 0;          ///< f64 and f128
      float             f32 = 0;          ///< f32
      bool              boolean = false;
      char              character = 0;
      std::string       text;             ///< string, name (its string) and bytes (lowercase hex)

      /// The integer magnitude.
      unsigned __int128 magnitude() const { return read_u128( magnitude_lo, magnitude_hi ); }

      /// Sets the integer magnitude.
      void set_magnitude( unsigned __int128 value ) {
         magnitude_lo = static_cast<uint64_t>( value );
         magnitude_hi = static_cast<uint64_t>( value >> ( sizeof(uint64_t) * bits_per_byte ) );
      }

      arg_kind kind() const {
         switch ( tag ) {
            case print_arg_tag::i64: case print_arg_tag::u64: case print_arg_tag::i128: case print_arg_tag::u128:
               return arg_kind::integer;
            case print_arg_tag::f32: case print_arg_tag::f64: case print_arg_tag::f128:
               return arg_kind::floating;
            case print_arg_tag::boolean:
               return arg_kind::boolean;
            case print_arg_tag::character:
               return arg_kind::character;
            case print_arg_tag::string: case print_arg_tag::name: case print_arg_tag::bytes:
               return arg_kind::string;
         }
         return arg_kind::string;
      }
   };

   /// The decoded arguments of one call, at most the chain's limit. A fixed array rather than a vector: the
   /// native heap aligns to 8 bytes while the compiler assumes `operator new` memory is 16-byte aligned, and
   /// moving an element into fresh vector storage can use aligned vector stores.
   struct arg_list {
      std::array<arg, max_args> items;
      std::size_t               count = 0;

      std::size_t size() const { return count; }
      const arg&  operator[]( std::size_t i ) const { return items[i]; }
   };

   /// Reads the packed arguments.
   class arg_reader {
    public:
      explicit arg_reader( std::string_view args ) : rest( args ) {}

      bool empty() const { return rest.empty(); }

      bool read_bytes( std::size_t size, std::string_view& out ) {
         if ( rest.size() < size )
            return false;
         out  = rest.substr( 0, size );
         rest = rest.substr( size );
         return true;
      }

      template <typename UInt>
      bool read_le( UInt& out ) {
         std::string_view bytes;
         if ( !read_bytes( sizeof(UInt), bytes ) )
            return false;
         out = 0;
         for ( std::size_t i = 0; i < sizeof(UInt); ++i )
            out |= static_cast<UInt>( static_cast<uint8_t>( bytes[i] ) ) << ( bits_per_byte * i );
         return true;
      }

      /// A varuint32 the way sysio::unsigned_int reads it: at most five bytes.
      bool read_varuint32( uint32_t& out ) {
         out = 0;
         uint32_t shift = 0;
         uint8_t  byte  = 0;
         do {
            std::string_view b;
            if ( !read_bytes( 1, b ) )
               return false;
            byte = static_cast<uint8_t>( b[0] );
            out |= uint32_t( byte & sysio::detail::varint::payload_mask ) << shift;
            shift += sysio::detail::varint::bits_per_byte;
         } while ( ( byte & sysio::detail::varint::continuation_bit ) &&
                   shift < sysio::detail::varint::unsigned_int_bits );
         return true;
      }

    private:
      std::string_view rest;
   };

   std::optional<print_arg_tag> to_tag( uint8_t byte ) {
      for ( print_arg_tag tag : all_tags )
         if ( static_cast<uint8_t>( sysio::print_detail::tag_byte( tag ) ) == byte )
            return tag;
      return std::nullopt;
   }

   /// Decodes every packed argument; on failure sets `reason` and returns false.
   bool decode_args( std::string_view packed, arg_list& args, std::string& reason ) {
      arg_reader  in( packed );
      std::size_t bytes_total = 0;
      while ( !in.empty() ) {
         if ( args.size() == max_args ) {
            reason = "more than 128 arguments";
            return false;
         }
         std::string_view tag_byte;
         in.read_bytes( 1, tag_byte );
         const std::optional<print_arg_tag> tag = to_tag( static_cast<uint8_t>( tag_byte[0] ) );
         if ( !tag ) {
            reason = "unknown argument tag";
            return false;
         }
         arg a;
         a.tag   = *tag;
         bool ok = true;
         switch ( *tag ) {
            case print_arg_tag::i64: {
               uint64_t v = 0;
               ok = in.read_le( v );
               const int64_t s = static_cast<int64_t>( v );
               a.negative  = s < 0;
               a.set_magnitude( a.negative ? uint64_t( 0 ) - v : v );
               break;
            }
            case print_arg_tag::u64: {
               uint64_t v = 0;
               ok = in.read_le( v );
               a.set_magnitude( v );
               break;
            }
            case print_arg_tag::i128:
            case print_arg_tag::u128: {
               uint64_t lo = 0, hi = 0;
               ok = in.read_le( lo ) && in.read_le( hi );
               const unsigned __int128 v = read_u128( lo, hi );
               a.negative  = *tag == print_arg_tag::i128 && static_cast<__int128>( v ) < 0;
               a.set_magnitude( a.negative ? ( unsigned __int128 )0 - v : v );
               break;
            }
            case print_arg_tag::f32: {
               uint32_t v = 0;
               ok    = in.read_le( v );
               a.f32 = __builtin_bit_cast( float, v );
               break;
            }
            case print_arg_tag::f64: {
               uint64_t v = 0;
               ok    = in.read_le( v );
               a.f64 = __builtin_bit_cast( double, v );
               break;
            }
            case print_arg_tag::f128: {
               // Packed by this native build: its own long double, zero-padded to 16 bytes.
               std::string_view bytes;
               ok = in.read_bytes( sysio::print_detail::f128_size, bytes );
               if ( ok ) {
                  long double v = 0;
                  std::memcpy( &v, bytes.data(), sizeof(v) );
                  a.f64 = static_cast<double>( v );
               }
               break;
            }
            case print_arg_tag::boolean: {
               std::string_view b;
               ok = in.read_bytes( 1, b );
               if ( ok && static_cast<uint8_t>( b[0] ) > 1 ) {
                  reason = "boolean argument is not 0 or 1";
                  return false;
               }
               a.boolean = ok && b[0] == 1;
               break;
            }
            case print_arg_tag::character: {
               std::string_view b;
               ok          = in.read_bytes( 1, b );
               a.character = ok ? b[0] : 0;
               break;
            }
            case print_arg_tag::name: {
               uint64_t v = 0;
               ok     = in.read_le( v );
               a.text = sysio::name( v ).to_string();
               break;
            }
            case print_arg_tag::string:
            case print_arg_tag::bytes: {
               uint32_t         size = 0;
               std::string_view bytes;
               ok = in.read_varuint32( size ) && in.read_bytes( size, bytes );
               if ( ok && *tag == print_arg_tag::bytes ) {
                  bytes_total += size;
                  if ( bytes_total > max_bytes_total ) {
                     reason = "bytes arguments above 32 KiB in total";
                     return false;
                  }
                  for ( char c : bytes ) {
                     a.text += lower_hex_digits[static_cast<uint8_t>( c ) >> 4];
                     a.text += lower_hex_digits[static_cast<uint8_t>( c ) & 0x0f];
                  }
               } else if ( ok ) {
                  a.text.assign( bytes );
               }
               break;
            }
         }
         if ( !ok ) {
            reason = "truncated arguments";
            return false;
         }
         args.items[args.count++] = std::move( a );
      }
      return true;
   }

   // ---------------------------------------------------------------------------------------------------------------
   // Exact decimal conversion of binary floating point, for the native tester's float formatting.

   /// A non-negative decimal: 0.digits x 10^point, `digits` without leading or trailing zeros; empty for zero.
   struct decimal {
      std::string digits;
      int         point = 0;
   };

   /// Base of the big-integer limbs.
   constexpr uint32_t limb_base = 1000000000;
   /// Decimal digits per limb.
   constexpr int limb_digits = 9;
   /// Largest power of two used as one multiplication step (keeps limb * step below 2^64).
   constexpr uint32_t pow2_step_bits = 29;
   /// 5^13, the largest power of five used as one multiplication step.
   constexpr uint64_t pow5_step = 1220703125;
   constexpr int      pow5_step_exp = 13;

   /// Multiplies the base-1e9 big integer by `factor` (at most `pow5_step`). Every product fits 64 bits: no 128-bit
   /// division, which in a native build would call the wasm-ABI compiler builtins librt provides.
   void multiply( std::vector<uint32_t>& limbs, uint64_t factor ) {
      uint64_t carry = 0;
      for ( uint32_t& limb : limbs ) {
         const uint64_t product = uint64_t( limb ) * factor + carry;
         limb  = static_cast<uint32_t>( product % limb_base );
         carry = product / limb_base;
      }
      while ( carry != 0 ) {
         limbs.push_back( static_cast<uint32_t>( carry % limb_base ) );
         carry /= limb_base;
      }
   }

   /// The exact decimal value of `mantissa * 2^exponent`.
   decimal exact_decimal( uint64_t mantissa, int exponent ) {
      decimal result;
      if ( mantissa == 0 )
         return result;
      std::vector<uint32_t> limbs;
      for ( uint64_t m = mantissa; m != 0; m /= limb_base )
         limbs.push_back( static_cast<uint32_t>( m % limb_base ) );
      int shift = 0;
      if ( exponent >= 0 ) {
         for ( int left = exponent; left > 0; ) {
            const int step = left < int( pow2_step_bits ) ? left : int( pow2_step_bits );
            multiply( limbs, uint64_t( 1 ) << step );
            left -= step;
         }
      } else {
         // m * 2^-k = m * 5^k / 10^k
         int left = -exponent;
         shift    = exponent;
         for ( ; left >= pow5_step_exp; left -= pow5_step_exp )
            multiply( limbs, pow5_step );
         uint64_t rest = 1;
         for ( ; left > 0; --left )
            rest *= 5;
         multiply( limbs, rest );
      }
      std::string digits = std::to_string( limbs.back() );
      for ( std::size_t i = limbs.size() - 1; i-- > 0; ) {
         std::string part = std::to_string( limbs[i] );
         digits.append( limb_digits - part.size(), '0' );
         digits += part;
      }
      result.point = int( digits.size() ) + shift;
      while ( !digits.empty() && digits.back() == '0' )
         digits.pop_back();
      result.digits = std::move( digits );
      return result;
   }

   /// Rounds `d` to `n` significant digits (n may be zero or negative: the value then rounds to 0 or to one unit
   /// at position `point - n`), half to even.
   decimal round_digits( decimal d, int n ) {
      if ( d.digits.empty() || n >= int( d.digits.size() ) )
         return d;
      bool round_up = false;
      if ( n >= 0 ) {
         const char next = d.digits[n];
         const bool rest_nonzero = d.digits.find_first_not_of( '0', n + 1 ) != std::string::npos;
         const bool prev_odd     = n > 0 && ( ( d.digits[n - 1] - '0' ) % 2 == 1 );
         round_up = next > '5' || ( next == '5' && ( rest_nonzero || prev_odd ) );
      }
      d.digits.resize( n > 0 ? n : 0 );
      if ( round_up ) {
         int i = n - 1;
         for ( ; i >= 0 && d.digits[i] == '9'; --i )
            d.digits[i] = '0';
         if ( i >= 0 ) {
            ++d.digits[i];
         } else {
            d.digits.insert( d.digits.begin(), '1' );
            ++d.point;
         }
      }
      while ( !d.digits.empty() && d.digits.back() == '0' )
         d.digits.pop_back();
      if ( d.digits.empty() )
         d.point = 0;
      return d;
   }

   /// Compares two decimals.
   int compare( const decimal& a, const decimal& b ) {
      if ( a.digits.empty() || b.digits.empty() )
         return int( !a.digits.empty() ) - int( !b.digits.empty() );
      if ( a.point != b.point )
         return a.point < b.point ? -1 : 1;
      const int c = a.digits.compare( b.digits );
      return c < 0 ? -1 : ( c > 0 ? 1 : 0 );
   }

   /// A finite non-negative binary floating-point value as mantissa * 2^exponent, with the parameters to find the
   /// shortest decimal that reads back as the same value.
   struct binary_float {
      uint64_t mantissa = 0;
      int      exponent = 0;
      bool     lower_gap_halved = false; ///< a power of two: the next lower value is half an ulp away
   };

   template <typename Float>
   binary_float decompose( Float value ) {
      using bits_t = std::conditional_t<sizeof(Float) == sizeof(uint32_t), uint32_t, uint64_t>;
      constexpr int mantissa_bits = std::numeric_limits<Float>::digits - 1;
      constexpr int exponent_bits = int( sizeof(bits_t) * bits_per_byte ) - 1 - mantissa_bits;
      constexpr int exponent_bias = std::numeric_limits<Float>::max_exponent - 1 + mantissa_bits;
      const bits_t  bits     = __builtin_bit_cast( bits_t, value );
      const bits_t  fraction = bits & ( ( bits_t( 1 ) << mantissa_bits ) - 1 );
      const int     biased   = int( ( bits >> mantissa_bits ) & ( ( bits_t( 1 ) << exponent_bits ) - 1 ) );
      binary_float result;
      if ( biased == 0 ) {
         result.mantissa = fraction;
         result.exponent = 1 - exponent_bias;
      } else {
         result.mantissa         = fraction | ( bits_t( 1 ) << mantissa_bits );
         result.exponent         = biased - exponent_bias;
         result.lower_gap_halved = fraction == 0 && biased > 1;
      }
      return result;
   }

   /// The shortest decimal, rounded correctly, that reads back as `value` (finite, non-negative).
   template <typename Float>
   decimal shortest_decimal( Float value ) {
      const binary_float b = decompose( value );
      const decimal exact = exact_decimal( b.mantissa, b.exponent );
      if ( exact.digits.empty() )
         return exact;
      // The values halfway to the neighbours; a decimal strictly between them reads back as `value`, and one on
      // them does when the mantissa is even (round half to even).
      const decimal high = exact_decimal( 2 * b.mantissa + 1, b.exponent - 1 );
      const decimal low  = b.lower_gap_halved ? exact_decimal( 4 * b.mantissa - 1, b.exponent - 2 )
                                              : exact_decimal( 2 * b.mantissa - 1, b.exponent - 1 );
      const bool even = b.mantissa % 2 == 0;
      for ( int n = 1; n < int( exact.digits.size() ); ++n ) {
         const decimal candidate = round_digits( exact, n );
         const int     vs_low    = compare( candidate, low );
         const int     vs_high   = compare( candidate, high );
         if ( ( vs_low > 0 || ( even && vs_low == 0 ) ) && ( vs_high < 0 || ( even && vs_high == 0 ) ) )
            return candidate;
      }
      return exact;
   }

   std::string exponent_string( int exponent, bool upper ) {
      std::string result( 1, upper ? 'E' : 'e' );
      result += exponent < 0 ? '-' : '+';
      const std::string digits = std::to_string( exponent < 0 ? -exponent : exponent );
      if ( digits.size() < 2 )
         result += '0';
      result += digits;
      return result;
   }

   /// `d` in exponent notation with `fraction_digits` digits after the point (-1: all of `d`'s digits).
   std::string exp_notation( const decimal& d, int fraction_digits, bool alt, bool upper ) {
      std::string digits = d.digits.empty() ? std::string( "0" ) : d.digits;
      if ( fraction_digits >= 0 )
         digits.resize( fraction_digits + 1, '0' );
      std::string result( 1, digits[0] );
      if ( digits.size() > 1 || alt )
         result += '.';
      result.append( digits, 1 );
      result += exponent_string( d.digits.empty() ? 0 : d.point - 1, upper );
      return result;
   }

   /// `d` in fixed notation with `fraction_digits` digits after the point (-1: as many as `d` needs).
   std::string fixed_notation( const decimal& d, int fraction_digits, bool alt ) {
      std::string integral, fraction;
      if ( d.digits.empty() || d.point <= 0 ) {
         integral = "0";
         if ( !d.digits.empty() )
            fraction = std::string( -d.point, '0' ) + d.digits;
      } else if ( d.point >= int( d.digits.size() ) ) {
         integral = d.digits + std::string( d.point - d.digits.size(), '0' );
      } else {
         integral = d.digits.substr( 0, d.point );
         fraction = d.digits.substr( d.point );
      }
      if ( fraction_digits >= 0 )
         fraction.resize( fraction_digits, '0' );
      if ( fraction.empty() && !alt )
         return integral;
      return integral + "." + fraction;
   }

   /// A parsed replacement-field spec.
   struct format_spec {
      char fill      = ' ';
      char align     = 0; ///< '<', '>', '^', or 0 for the default
      char sign      = 0; ///< '+', '-', ' ', or 0
      bool alt       = false;
      bool zero      = false;
      int  width     = 0;
      int  precision = -1;
      char type      = 0;
   };

   /// Formats one print_fmt call.
   class print_formatter {
    public:
      print_formatter( std::string_view fmt, const arg_list& args ) : fmt( fmt ), args( args ) {}

      /// Formats the whole call; on failure stops and records the reason.
      bool run() {
         std::size_t i = 0;
         while ( i < fmt.size() ) {
            const char c = fmt[i];
            if ( c == '{' ) {
               if ( i + 1 < fmt.size() && fmt[i + 1] == '{' ) {
                  if ( !append( "{" ) )
                     return false;
                  i += 2;
                  continue;
               }
               if ( !replacement_field( i ) )
                  return false;
            } else if ( c == '}' ) {
               if ( i + 1 < fmt.size() && fmt[i + 1] == '}' ) {
                  if ( !append( "}" ) )
                     return false;
                  i += 2;
                  continue;
               }
               return fail( "unmatched '}' in format string" );
            } else {
               const std::size_t next = fmt.find_first_of( "{}", i );
               const std::size_t end  = next == std::string_view::npos ? fmt.size() : next;
               if ( !append( fmt.substr( i, end - i ) ) )
                  return false;
               i = end;
            }
         }
         return true;
      }

      std::string out;
      std::string reason;

    private:
      bool fail( std::string_view why ) {
         if ( reason.empty() )
            reason = why;
         return false;
      }

      bool append( std::string_view text ) {
         if ( out.size() + text.size() > max_output_size ) {
            out.append( text.substr( 0, max_output_size - out.size() ) );
            return fail( "output above 64 KiB" );
         }
         out.append( text );
         return true;
      }

      /// Resolves an argument id (or the next automatic one) to an argument.
      const arg* next_arg( std::optional<std::size_t> id ) {
         if ( id ) {
            if ( indexing == indexing_mode::automatic ) {
               fail( "cannot switch from automatic to manual argument indexing" );
               return nullptr;
            }
            indexing = indexing_mode::manual;
         } else {
            if ( indexing == indexing_mode::manual ) {
               fail( "cannot switch from manual to automatic argument indexing" );
               return nullptr;
            }
            indexing = indexing_mode::automatic;
            id       = next_auto_id++;
         }
         if ( *id >= args.size() ) {
            fail( "argument not found" );
            return nullptr;
         }
         return &args[*id];
      }

      /// Parses an optional decimal argument id at `i`.
      bool parse_arg_id( std::size_t& i, std::optional<std::size_t>& id ) {
         if ( i < fmt.size() && fmt[i] >= '0' && fmt[i] <= '9' ) {
            std::size_t value = 0;
            while ( i < fmt.size() && fmt[i] >= '0' && fmt[i] <= '9' ) {
               value = value * 10 + std::size_t( fmt[i] - '0' );
               if ( value > max_args )
                  return fail( "argument not found" );
               ++i;
            }
            id = value;
         } else if ( i < fmt.size() && fmt[i] != '}' && fmt[i] != ':' ) {
            return fail( "invalid argument id" );
         }
         return true;
      }

      /// Parses a width or precision: digits, or a nested `{}` / `{n}` naming an integer argument.
      bool parse_count( std::size_t& i, int& out ) {
         if ( i < fmt.size() && fmt[i] == '{' ) {
            ++i;
            std::optional<std::size_t> id;
            if ( !parse_arg_id( i, id ) )
               return false;
            if ( i >= fmt.size() || fmt[i] != '}' )
               return fail( "invalid dynamic width or precision" );
            ++i;
            const arg* a = next_arg( id );
            if ( a == nullptr )
               return false;
            if ( a->kind() != arg_kind::integer )
               return fail( "width or precision is not an integer" );
            if ( a->negative )
               return fail( "negative width or precision" );
            if ( a->magnitude() > max_width_precision )
               return fail( "width or precision above 1024" );
            out = int( a->magnitude() );
            return true;
         }
         uint32_t value = 0;
         while ( i < fmt.size() && fmt[i] >= '0' && fmt[i] <= '9' ) {
            value = value * 10 + uint32_t( fmt[i] - '0' );
            if ( value > max_width_precision )
               return fail( "width or precision above 1024" );
            ++i;
         }
         out = int( value );
         return true;
      }

      bool parse_spec( std::size_t& i, format_spec& spec ) {
         auto is_align = []( char c ) { return c == '<' || c == '>' || c == '^'; };
         if ( i + 1 < fmt.size() && is_align( fmt[i + 1] ) && fmt[i] != '{' && fmt[i] != '}' ) {
            spec.fill  = fmt[i];
            spec.align = fmt[i + 1];
            i += 2;
         } else if ( i < fmt.size() && is_align( fmt[i] ) ) {
            spec.align = fmt[i++];
         }
         if ( i < fmt.size() && ( fmt[i] == '+' || fmt[i] == '-' || fmt[i] == ' ' ) )
            spec.sign = fmt[i++];
         if ( i < fmt.size() && fmt[i] == '#' ) {
            spec.alt = true;
            ++i;
         }
         if ( i < fmt.size() && fmt[i] == '0' ) {
            spec.zero = true;
            ++i;
         }
         if ( !parse_count( i, spec.width ) )
            return false;
         if ( i < fmt.size() && fmt[i] == '.' ) {
            ++i;
            if ( i >= fmt.size() || !( fmt[i] == '{' || ( fmt[i] >= '0' && fmt[i] <= '9' ) ) )
               return fail( "missing precision" );
            if ( !parse_count( i, spec.precision ) )
               return false;
         }
         // The chain drops the locale flag; so does the tester.
         if ( i < fmt.size() && fmt[i] == 'L' )
            ++i;
         if ( i < fmt.size() && fmt[i] != '}' )
            spec.type = fmt[i++];
         if ( i >= fmt.size() || fmt[i] != '}' )
            return fail( "invalid format specifier" );
         return true;
      }

      bool replacement_field( std::size_t& i ) {
         ++i; // '{'
         std::optional<std::size_t> id;
         if ( !parse_arg_id( i, id ) )
            return false;
         if ( i >= fmt.size() || ( fmt[i] != ':' && fmt[i] != '}' ) )
            return fail( "invalid replacement field" );
         const arg* a = next_arg( id );
         if ( a == nullptr )
            return false;
         format_spec spec;
         if ( i < fmt.size() && fmt[i] == ':' ) {
            ++i;
            if ( !parse_spec( i, spec ) )
               return false;
         } else if ( i >= fmt.size() || fmt[i] != '}' ) {
            return fail( "invalid replacement field" );
         }
         ++i; // '}'
         return format_arg( *a, spec );
      }

      static bool is_integer_type( char t ) {
         return t == 'd' || t == 'x' || t == 'X' || t == 'b' || t == 'B' || t == 'o' || t == 'c';
      }

      bool format_arg( const arg& a, const format_spec& spec ) {
         switch ( a.kind() ) {
            case arg_kind::integer:
               return format_integer( a.negative, a.magnitude(), spec );
            case arg_kind::floating:
               return a.tag == print_arg_tag::f32 ? format_float( a.f32, spec ) : format_float( a.f64, spec );
            case arg_kind::boolean:
               if ( is_integer_type( spec.type ) && spec.type != 'c' )
                  return format_integer( false, a.boolean ? 1 : 0, spec );
               if ( spec.type != 0 && spec.type != 's' )
                  return fail( "invalid format specifier for bool" );
               return format_string( a.boolean ? "true" : "false", spec, false );
            case arg_kind::character:
               if ( is_integer_type( spec.type ) && spec.type != 'c' )
                  return format_integer( a.character < 0, a.character < 0 ? -int( a.character ) : a.character, spec );
               if ( spec.type != 0 && spec.type != 'c' && spec.type != '?' )
                  return fail( "invalid format specifier for char" );
               if ( spec.precision >= 0 )
                  return fail( "precision not allowed for char" );
               return format_string( std::string_view( &a.character, 1 ), spec, spec.type == '?', '\'' );
            case arg_kind::string:
               if ( spec.type != 0 && spec.type != 's' && spec.type != '?' )
                  return fail( "invalid format specifier for string" );
               return format_string( a.text, spec, spec.type == '?' );
         }
         return fail( "invalid argument" );
      }

      /// Pads `body` (whose sign and prefix are its first `prefix_size` characters) to the spec's width.
      bool pad( std::string body, std::size_t prefix_size, const format_spec& spec, char default_align, bool numeric ) {
         const std::size_t width = std::size_t( spec.width );
         if ( body.size() >= width )
            return append( body );
         const std::size_t padding = width - body.size();
         if ( numeric && spec.zero && spec.align == 0 ) {
            body.insert( prefix_size, padding, '0' );
            return append( body );
         }
         const char  align  = spec.align != 0 ? spec.align : default_align;
         std::size_t before = align == '>' ? padding : align == '^' ? padding / 2 : 0;
         std::string result( before, spec.fill );
         result += body;
         result.append( padding - before, spec.fill );
         return append( result );
      }

      bool format_integer( bool negative, unsigned __int128 magnitude, const format_spec& spec ) {
         if ( spec.precision >= 0 )
            return fail( "precision not allowed for an integer" );
         if ( spec.type != 0 && !is_integer_type( spec.type ) )
            return fail( "invalid format specifier for an integer" );
         if ( spec.type == 'c' ) {
            if ( negative || magnitude > 0xff )
               return fail( "integer out of range for 'c'" );
            const char c = char( magnitude );
            return format_string( std::string_view( &c, 1 ), spec, false );
         }
         uint32_t    base   = 10;
         const char* digits = lower_hex_digits;
         std::string prefix;
         switch ( spec.type ) {
            case 'x': base = 16; prefix = "0x"; break;
            case 'X': base = 16; prefix = "0X"; digits = upper_hex_digits; break;
            case 'b': base = 2;  prefix = "0b"; break;
            case 'B': base = 2;  prefix = "0B"; break;
            case 'o': base = 8;  prefix = magnitude != 0 ? "0" : ""; break;
            default: break;
         }
         std::string text;
         do {
            text.insert( text.begin(), digits[divide_small( magnitude, base )] );
         } while ( magnitude != 0 );
         std::string head;
         if ( negative )
            head = "-";
         else if ( spec.sign == '+' || spec.sign == ' ' )
            head = std::string( 1, spec.sign );
         if ( spec.alt )
            head += prefix;
         return pad( head + text, head.size(), spec, '>', true );
      }

      template <typename Float>
      bool format_float( Float value, const format_spec& spec ) {
         const char t     = spec.type;
         const bool upper = t == 'E' || t == 'F' || t == 'G';
         if ( t != 0 && t != 'e' && t != 'E' && t != 'f' && t != 'F' && t != 'g' && t != 'G' )
            return fail( t == 'a' || t == 'A' ? "hexadecimal float not supported by the native tester"
                                              : "invalid format specifier for floating point" );
         const bool negative = __builtin_signbit( value );
         std::string head;
         if ( negative )
            head = "-";
         else if ( spec.sign == '+' || spec.sign == ' ' )
            head = std::string( 1, spec.sign );
         if ( __builtin_isnan( value ) || __builtin_isinf( value ) ) {
            format_spec no_zero = spec;
            no_zero.zero        = false;
            const char* text    = __builtin_isnan( value ) ? ( upper ? "NAN" : "nan" ) : ( upper ? "INF" : "inf" );
            return pad( head + text, head.size(), no_zero, '>', true );
         }
         const Float        magnitude = negative ? -value : value;
         const binary_float bin       = decompose( magnitude );
         const decimal      exact     = exact_decimal( bin.mantissa, bin.exponent );
         std::string body;
         if ( t == 'e' || t == 'E' ) {
            const int p = spec.precision >= 0 ? spec.precision : 6;
            body = exp_notation( round_digits( exact, p + 1 ), p, spec.alt, upper );
         } else if ( t == 'f' || t == 'F' ) {
            const int p = spec.precision >= 0 ? spec.precision : 6;
            body = fixed_notation( round_digits( exact, exact.point + p ), p, spec.alt );
         } else if ( t == 'g' || t == 'G' || spec.precision >= 0 ) {
            const int     p       = spec.precision > 0 ? spec.precision : ( spec.precision == 0 ? 1 : 6 );
            const decimal rounded = round_digits( exact, p );
            const int     x       = rounded.digits.empty() ? 0 : rounded.point - 1;
            if ( x < -4 || x >= p )
               body = exp_notation( rounded, spec.alt ? p - 1 : -1, spec.alt, upper );
            else
               body = fixed_notation( rounded, spec.alt ? p - 1 - x : -1, spec.alt );
         } else {
            // The shortest decimal that reads back; exponent notation outside fmt's range for the type.
            const int     exp_upper = std::numeric_limits<Float>::digits10 + 1 < 16
                                         ? std::numeric_limits<Float>::digits10 + 1 : 16;
            const decimal shortest  = shortest_decimal( magnitude );
            const int     x         = shortest.digits.empty() ? 0 : shortest.point - 1;
            if ( x < -4 || x >= exp_upper )
               body = exp_notation( shortest, -1, spec.alt, false );
            else
               body = fixed_notation( shortest, -1, spec.alt );
         }
         return pad( head + body, head.size(), spec, '>', true );
      }

      bool format_string( std::string_view text, const format_spec& spec, bool debug, char quote = '"' ) {
         if ( spec.sign != 0 || spec.alt || spec.zero )
            return fail( "sign, '#' and '0' not allowed for a string" );
         std::string body;
         if ( debug ) {
            body += quote;
            for ( char c : text ) {
               switch ( c ) {
                  case '\t': body += "\\t"; break;
                  case '\n': body += "\\n"; break;
                  case '\r': body += "\\r"; break;
                  case '\\': body += "\\\\"; break;
                  default:
                     if ( c == quote ) {
                        body += '\\';
                        body += c;
                     } else if ( static_cast<uint8_t>( c ) < 0x20 || c == 0x7f ) {
                        body += "\\u{";
                        if ( static_cast<uint8_t>( c ) >> 4 )
                           body += lower_hex_digits[static_cast<uint8_t>( c ) >> 4];
                        body += lower_hex_digits[static_cast<uint8_t>( c ) & 0x0f];
                        body += '}';
                     } else {
                        body += c;
                     }
               }
            }
            body += quote;
         } else {
            body.assign( text );
         }
         if ( spec.precision >= 0 && body.size() > std::size_t( spec.precision ) )
            body.resize( spec.precision );
         return pad( std::move( body ), 0, spec, '<', false );
      }

      enum class indexing_mode { unset, automatic, manual };

      std::string_view        fmt;
      const arg_list&         args;
      indexing_mode           indexing     = indexing_mode::unset;
      std::size_t             next_auto_id = 0;
   };
} // namespace

namespace sysio { namespace cdt {
   std::string format_print_fmt( std::string_view fmt, std::string_view args ) {
      if ( fmt.size() > max_format_size )
         return std::string( error_prefix ) + "format string above 64 KiB" + std::string( error_suffix );
      arg_list         decoded;
      std::string      reason;
      if ( !decode_args( args, decoded, reason ) )
         return std::string( error_prefix ) + reason + std::string( error_suffix );
      print_formatter formatter( fmt, decoded );
      if ( formatter.run() )
         return std::move( formatter.out );
      // Like the chain, cut the text so that it and the marker together stay within the output limit.
      const std::string marker = std::string( error_prefix ) + formatter.reason + std::string( error_suffix );
      return formatter.out.substr( 0, max_output_size - marker.size() ) + marker;
   }
}} // namespace sysio::cdt
