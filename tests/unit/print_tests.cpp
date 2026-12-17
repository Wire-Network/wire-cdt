/**
 *  @file
 *  Tests sysio::print_fmt and sysio::print: the exact print_fmt wire bytes each argument type packs to, the one-call
 *  behaviour of print, the print() members of the CDT types, the libc stdio route, and the native tester's
 *  formatting of the packed arguments.
 */
#include <sysio/sysio.hpp>
#include <sysio/asset.hpp>
#include <sysio/bitset.hpp>
#include <sysio/fixed_bytes.hpp>
#include <sysio/rope.hpp>
#include <sysio/tester.hpp>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace sysio::native;
using sysio::print_arg_tag;
using namespace std::literals;

/// The blocks operator new gave out that are still in use, to find a leak. The heap's size does not show one: the
/// native heap reuses memory only once it is full.
static int64_t live_blocks = 0;

void* operator new( std::size_t size ) {
   ++live_blocks;
   return std::malloc( size );
}

void operator delete( void* block ) noexcept {
   if ( block != nullptr )
      --live_blocks;
   std::free( block );
}

void operator delete( void* block, std::size_t ) noexcept { operator delete( block ); }

/// cdt-musl's stdio output hook, which libsysio defines on top of print_fmt.
extern "C" void prints_l( const char* text, size_t size );

namespace {
   /// One captured print_fmt host call.
   struct captured_call {
      std::string fmt;
      std::string args;
   };

   /// Replaces the print_fmt intrinsic with a recorder for its lifetime; restores the previous one after.
   class print_recorder {
    public:
      print_recorder() : previous( intrinsics::get_intrinsic<intrinsics::print_fmt>() ) {
         intrinsics::set_intrinsic<intrinsics::print_fmt>(
            [this]( const char* fmt, uint32_t fmt_len, const char* args, uint32_t args_len ) {
               calls.push_back( { std::string( fmt, fmt_len ), std::string( args, args_len ) } );
            } );
      }
      ~print_recorder() { intrinsics::set_intrinsic<intrinsics::print_fmt>( previous ); }

      std::vector<captured_call> calls;

    private:
      decltype( intrinsics::get_intrinsic<intrinsics::print_fmt>() ) previous;
   };

   /// The print_fmt calls `f` makes. The checks on them run after the recorder is gone, so a failure message
   /// reaches the console instead of the recorder.
   template <typename F>
   std::vector<captured_call> record( F&& f ) {
      print_recorder recorder;
      f();
      return std::move( recorder.calls );
   }

   /// The tag byte of `t`.
   std::string tag( print_arg_tag t ) { return std::string( 1, sysio::print_detail::tag_byte( t ) ); }

   /// Bytes from a list of values (each 0..255).
   std::string bytes( std::initializer_list<int> values ) {
      std::string result;
      for ( int v : values ) result += static_cast<char>( v );
      return result;
   }

   /// The args `print_fmt( "{}", value )` packs.
   template <typename T>
   std::string packed( T&& value ) {
      const auto calls = record( [&]() { sysio::print_fmt( "{}", std::forward<T>( value ) ); } );
      return calls.size() == 1 ? calls[0].args : std::string( "<not one call>" );
   }

   /// What the native tester's console prints for one print_fmt call.
   template <typename... Args>
   std::string formatted( sysio_fmt::format_string<Args...> f, Args&&... args ) {
      const auto calls = record( [&]() { sysio::print_fmt( f, std::forward<Args>( args )... ); } );
      if ( calls.size() != 1 )
         return "<not one call>";
      return sysio::cdt::format_print_fmt( calls[0].fmt, calls[0].args );
   }

   /// A type that prints only through its print() member.
   struct member_printer {
      void print() const { sysio::print_fmt( "<member>" ); }
   };
}

namespace printable {
   /// A type that prints only through a free function in its namespace.
   struct free_printer { int value; };
   inline void print( const free_printer& p ) { sysio::print_fmt( "<free {}>", p.value ); }

   /// A type with both: a const value prints through the function, any other through the member.
   struct both_printer {
      void print() const { sysio::print_fmt( "<member>" ); }
   };
   inline void print( const both_printer& ) { sysio::print_fmt( "<free>" ); }
}

// The bytes every tag packs to: the tag byte, then the value, little-endian.
SYSIO_TEST_BEGIN(pack_layout_test)
   CHECK_EQUAL( packed( int64_t{ -2 } ), tag( print_arg_tag::i64 ) + bytes( { 0xfe, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff } ) )
   CHECK_EQUAL( packed( int8_t{ 'a' } ), tag( print_arg_tag::character ) + "a" ) // the CDT's int8_t is char
   CHECK_EQUAL( packed( static_cast<signed char>( -1 ) ), tag( print_arg_tag::i64 ) + std::string( 8, '\xff' ) )
   CHECK_EQUAL( packed( short{ 0x102 } ), tag( print_arg_tag::i64 ) + bytes( { 2, 1, 0, 0, 0, 0, 0, 0 } ) )
   CHECK_EQUAL( packed( int32_t{ -1 } ), tag( print_arg_tag::i64 ) + std::string( 8, '\xff' ) )
   CHECK_EQUAL( packed( uint8_t{ 27 } ), tag( print_arg_tag::u64 ) + bytes( { 27, 0, 0, 0, 0, 0, 0, 0 } ) )
   CHECK_EQUAL( packed( uint32_t{ 0x01020304 } ), tag( print_arg_tag::u64 ) + bytes( { 4, 3, 2, 1, 0, 0, 0, 0 } ) )
   CHECK_EQUAL( packed( std::numeric_limits<uint64_t>::max() ), tag( print_arg_tag::u64 ) + std::string( 8, '\xff' ) )
   CHECK_EQUAL( packed( static_cast<__int128>( -1 ) ), tag( print_arg_tag::i128 ) + std::string( 16, '\xff' ) )
   CHECK_EQUAL( packed( ( static_cast<unsigned __int128>( 0x0102 ) << 64 ) | 0x0304 ),
                tag( print_arg_tag::u128 ) + bytes( { 4, 3, 0, 0, 0, 0, 0, 0, 2, 1, 0, 0, 0, 0, 0, 0 } ) )
   CHECK_EQUAL( packed( 1.0f ), tag( print_arg_tag::f32 ) + bytes( { 0, 0, 0x80, 0x3f } ) )
   CHECK_EQUAL( packed( 1.0 ), tag( print_arg_tag::f64 ) + bytes( { 0, 0, 0, 0, 0, 0, 0xf0, 0x3f } ) )
   // long double packs as binary128 where the target's is that, and as a double elsewhere: what the chain decodes.
   if constexpr ( sysio::print_detail::long_double_is_binary128 ) {
      CHECK_EQUAL( packed( 1.5L ), tag( print_arg_tag::f128 ) + std::string( 13, '\0' ) + bytes( { 0x80, 0xff, 0x3f } ) )
   } else {
      CHECK_EQUAL( packed( 1.5L ), tag( print_arg_tag::f64 ) + bytes( { 0, 0, 0, 0, 0, 0, 0xf8, 0x3f } ) )
   }
   CHECK_EQUAL( packed( true ), tag( print_arg_tag::boolean ) + bytes( { 1 } ) )
   CHECK_EQUAL( packed( false ), tag( print_arg_tag::boolean ) + bytes( { 0 } ) )
   CHECK_EQUAL( packed( 'x' ), tag( print_arg_tag::character ) + "x" )

   // Strings: varuint32 length, then the bytes.
   CHECK_EQUAL( packed( "abc" ), tag( print_arg_tag::string ) + bytes( { 3 } ) + "abc" )
   CHECK_EQUAL( packed( std::string( "abc" ) ), tag( print_arg_tag::string ) + bytes( { 3 } ) + "abc" )
   CHECK_EQUAL( packed( "abc"sv ), tag( print_arg_tag::string ) + bytes( { 3 } ) + "abc" )
   {
      const char* c_string = "hi";
      char        buffer[8] = "xy";              // stops at the first null
      char        full[3] = { 'a', 'b', 'c' };   // no null: never read past the end
      char*       mutable_string = buffer;
      CHECK_EQUAL( packed( c_string ), tag( print_arg_tag::string ) + bytes( { 2 } ) + "hi" )
      CHECK_EQUAL( packed( buffer ), tag( print_arg_tag::string ) + bytes( { 2 } ) + "xy" )
      CHECK_EQUAL( packed( full ), tag( print_arg_tag::string ) + bytes( { 3 } ) + "abc" )
      CHECK_EQUAL( packed( mutable_string ), tag( print_arg_tag::string ) + bytes( { 2 } ) + "xy" )
      CHECK_EQUAL( packed( static_cast<const char*>( nullptr ) ), tag( print_arg_tag::string ) + bytes( { 0 } ) )
   }
   {
      // A length past 127 takes two varuint32 bytes: 300 = 0xac 0x02.
      const std::string long_string( 300, 'z' );
      CHECK_EQUAL( packed( long_string ), tag( print_arg_tag::string ) + bytes( { 0xac, 0x02 } ) + long_string )
   }

   // name: its 64-bit value.
   CHECK_EQUAL( packed( sysio::name( 0x0102030405060708ULL ) ),
                tag( print_arg_tag::name ) + bytes( { 8, 7, 6, 5, 4, 3, 2, 1 } ) )

   // bytes: varuint32 length, then the bytes in order.
   {
      std::array<uint8_t, 20> raw{};
      for ( size_t i = 0; i < raw.size(); ++i ) raw[i] = static_cast<uint8_t>( i );
      std::string expected = tag( print_arg_tag::bytes ) + bytes( { 20 } );
      expected.append( reinterpret_cast<const char*>( raw.data() ), raw.size() );
      CHECK_EQUAL( packed( sysio::checksum160( raw ) ), expected )
      CHECK_EQUAL( packed( std::span<const uint8_t>( raw ) ), expected )
      const std::array<char, 2> two = { '\x0a', '\xff' };
      CHECK_EQUAL( packed( std::span<const char>( two ) ), tag( print_arg_tag::bytes ) + bytes( { 2, 0x0a, 0xff } ) )
   }

   // Types that print as strings pack their string form.
   CHECK_EQUAL( packed( sysio::asset( 10000, sysio::symbol( "SYS", 4 ) ) ),
                tag( print_arg_tag::string ) + bytes( { 10 } ) + "1.0000 SYS" )
   CHECK_EQUAL( packed( sysio::symbol( "SYS", 4 ) ), tag( print_arg_tag::string ) + bytes( { 5 } ) + "4,SYS" )
   CHECK_EQUAL( packed( sysio::symbol_code( "SYS" ) ), tag( print_arg_tag::string ) + bytes( { 3 } ) + "SYS" )
SYSIO_TEST_END

// One call per print_fmt, the format string passed through unchanged, the arguments in order.
SYSIO_TEST_BEGIN(print_fmt_call_test)
   {
      const auto calls = record( []() { sysio::print_fmt( "plain {{braces}}" ); } );
      REQUIRE_EQUAL( calls.size(), 1u )
      CHECK_EQUAL( calls[0].fmt, "plain {{braces}}" )
      CHECK_EQUAL( calls[0].args, "" )
   }
   {
      const auto calls = record( []() { sysio::print_fmt( "{} {:>4} {}", uint32_t{ 7 }, "ab", true ); } );
      REQUIRE_EQUAL( calls.size(), 1u )
      CHECK_EQUAL( calls[0].fmt, "{} {:>4} {}" )
      CHECK_EQUAL( calls[0].args, tag( print_arg_tag::u64 ) + bytes( { 7, 0, 0, 0, 0, 0, 0, 0 } ) +
                                  tag( print_arg_tag::string ) + bytes( { 2 } ) + "ab" +
                                  tag( print_arg_tag::boolean ) + bytes( { 1 } ) )
   }
   {
      // Arguments past the stack buffer go to the heap; the bytes are the same. 2000 = 0xd0 0x0f.
      const std::string big( 2000, 'q' );
      const auto calls = record( [&]() { sysio::print_fmt( "{}{}", big, 'e' ); } );
      REQUIRE_EQUAL( calls.size(), 1u )
      CHECK_EQUAL( calls[0].args,
                   tag( print_arg_tag::string ) + bytes( { 0xd0, 0x0f } ) + big + tag( print_arg_tag::character ) + "e" )
   }
   {
      // A string packs at most 4097 bytes (0x81 0x20) and bytes at most 2049 (0x81 0x10): one past each limit.
      const std::string text( 5000, 't' );
      const std::vector<unsigned char> raw( 3000, 0xab );
      const auto calls = record( [&]() { sysio::print_fmt( "{}{}", text, std::span<const unsigned char>( raw ) ); } );
      REQUIRE_EQUAL( calls.size(), 1u )
      CHECK_EQUAL( calls[0].args, tag( print_arg_tag::string ) + bytes( { 0x81, 0x20 } ) + text.substr( 0, 4097 ) +
                                  tag( print_arg_tag::bytes ) + bytes( { 0x81, 0x10 } ) + std::string( 2049, '\xab' ) )
   }
SYSIO_TEST_END

// One text or bytes value printed by itself prints whole, in pieces whose arguments fit the 512-byte stack buffer.
SYSIO_TEST_BEGIN(print_whole_test)
   const std::string text = [] {
      std::string t;
      for ( int i = 0; i < 5000; ++i ) t += static_cast<char>( 'a' + i % 26 );
      return t;
   }();
   const auto joined = []( const std::vector<captured_call>& calls ) {
      std::string all;
      bool        fits = true;
      for ( const captured_call& c : calls ) {
         fits = fits && c.args.size() <= sysio::print_detail::max_stack_args_size;
         all += sysio::cdt::format_print_fmt( c.fmt, c.args );
      }
      return fits ? all : std::string( "<a piece does not fit>" );
   };
   // 5000 bytes in pieces of 509 (0xfd 0x03): ten calls.
   const auto pieces = record( [&]() { sysio::printl( text.data(), text.size() ); } );
   REQUIRE_EQUAL( pieces.size(), 10u )
   CHECK_EQUAL( pieces[0].args, tag( print_arg_tag::string ) + bytes( { 0xfd, 0x03 } ) + text.substr( 0, 509 ) )
   CHECK_EQUAL( joined( pieces ), text )
   CHECK_EQUAL( joined( record( [&]() { sysio::print( text ); } ) ), text )
   CHECK_EQUAL( joined( record( [&]() { sysio::print( std::string_view( text ) ); } ) ), text )
   CHECK_EQUAL( joined( record( [&]() { sysio::print( text.c_str() ); } ) ), text )
   {
      // With another argument it is one call, cut at the output limit.
      const std::string marker = "<print_fmt error: output above 4096 bytes>";
      const auto        one    = record( [&]() { sysio::print( 'x', text ); } );
      REQUIRE_EQUAL( one.size(), 1u )
      CHECK_EQUAL( sysio::cdt::format_print_fmt( one[0].fmt, one[0].args ),
                   "x" + text.substr( 0, 4096 - marker.size() - 1 ) + marker )
   }
   CHECK_EQUAL( joined( record( [&]() { sysio::print( text, member_printer{} ); } ) ), text + "<member>" )
   CHECK_EQUAL( joined( record( [&]() { prints_l( text.data(), text.size() ); } ) ), text )
   CHECK_EQUAL( record( [&]() { sysio::printl( text.data(), 0 ); } ).size(), 0u )
   CHECK_EQUAL( record( [&]() { sysio::print( "" ); } ).size(), 0u )
   // A rope and a bitset longer than one call's 4 KiB output print whole through their print() members.
   const sysio::rope long_rope{ std::string_view( text ) };
   CHECK_EQUAL( joined( record( [&]() { long_rope.print(); } ) ), text )
   sysio::bitset long_bits;
   long_bits.resize( 5000 );
   for ( std::size_t i = 0; i < 5000; i += 3 ) long_bits.set( i );
   CHECK_EQUAL( long_bits.to_string().size(), 5000u )
   CHECK_EQUAL( joined( record( [&]() { long_bits.print(); } ) ), long_bits.to_string() )
   {
      std::vector<unsigned char> raw( 3000 );
      std::string                hex;
      for ( std::size_t i = 0; i < raw.size(); ++i ) {
         raw[i] = static_cast<unsigned char>( i );
         hex += "0123456789abcdef"[raw[i] >> 4];
         hex += "0123456789abcdef"[raw[i] & 0x0f];
      }
      const auto hex_pieces = record( [&]() { sysio::printhex( raw.data(), raw.size() ); } );
      CHECK_EQUAL( hex_pieces.size(), 6u )
      CHECK_EQUAL( joined( hex_pieces ), hex )
      // A span of bytes printed by itself prints whole too, whatever its extent and element type.
      const std::span<const unsigned char> bytes_span( raw );
      const auto span_pieces = record( [&]() { sysio::print( bytes_span ); } );
      CHECK_EQUAL( span_pieces.size(), 6u )
      CHECK_EQUAL( joined( span_pieces ), hex )
      const std::span<const unsigned char, 3000> fixed_span( raw.data(), 3000 );
      CHECK_EQUAL( joined( record( [&]() { sysio::print( fixed_span ); } ) ), hex )
      const std::span<const std::byte> byte_span( reinterpret_cast<const std::byte*>( raw.data() ), raw.size() );
      CHECK_EQUAL( joined( record( [&]() { sysio::print( byte_span ); } ) ), hex )
      CHECK_EQUAL( joined( record( [&]() { sysio::cout << bytes_span; } ) ), hex )
      // fixed_bytes prints whole the same way, through its print() member, print and cout; 2049 bytes pass the 2 KiB
      // limit on the bytes of one call.
      std::array<uint8_t, 2049> long_raw{};
      for ( std::size_t i = 0; i < long_raw.size(); ++i ) long_raw[i] = static_cast<uint8_t>( i );
      const sysio::fixed_bytes<2049> long_bytes( long_raw );
      const std::string long_hex = hex.substr( 0, 2 * 2049 );
      CHECK_EQUAL( joined( record( [&]() { long_bytes.print(); } ) ), long_hex )
      CHECK_EQUAL( joined( record( [&]() { sysio::print( long_bytes ); } ) ), long_hex )
      CHECK_EQUAL( joined( record( [&]() { sysio::cout << long_bytes; } ) ), long_hex )
   }
SYSIO_TEST_END

// print concatenates: one call with "{}{}..." when every argument packs, one per argument otherwise.
SYSIO_TEST_BEGIN(print_call_test)
   {
      const auto calls = record( []() { sysio::print( "x=", 5, ' ', sysio::name( "alice" ), 1.5 ); } );
      REQUIRE_EQUAL( calls.size(), 1u )
      CHECK_EQUAL( calls[0].fmt, "{}{}{}{}{}" )
   }
   {
      const auto calls = record( []() { sysio::print( "a", member_printer{}, 7 ); } );
      REQUIRE_EQUAL( calls.size(), 3u )
      CHECK_EQUAL( calls[0].fmt, "{}" )
      CHECK_EQUAL( calls[1].fmt, "<member>" )
      CHECK_EQUAL( calls[2].fmt, "{}" )
   }
   CHECK_PRINT( "x=5 alice", [](){ sysio::print( "x=", 5, ' ', sysio::name( "alice" ) ); } );
   CHECK_PRINT( "a<member>7", [](){ sysio::print( "a", member_printer{}, 7 ); } );
   CHECK_PRINT( "1 2", [](){ sysio::cout << 1 << " " << 2; } );
   CHECK_PRINT( "alice 1.0000 SYS 4,SYS SYS 000102", [](){
      const std::array<uint8_t, 3> raw = { 0, 1, 2 };
      sysio::cout << sysio::name( "alice" ) << " " << sysio::asset( 10000, sysio::symbol( "SYS", 4 ) ) << " "
                  << sysio::symbol( "SYS", 4 ) << " " << sysio::symbol_code( "SYS" ) << " " << sysio::fixed_bytes<3>( raw );
   } );
SYSIO_TEST_END

// Single values print as they always have; 128-bit integers are now decimal.
SYSIO_TEST_BEGIN(print_value_test)
   CHECK_PRINT("27", [](){ sysio::print((uint8_t)27); });
   CHECK_PRINT("34", [](){ sysio::print((int)34); });
   CHECK_PRINT("a", [](){ sysio::print((char)'a'); });
   CHECK_PRINT("b", [](){ sysio::print((int8_t)'b'); });
   CHECK_PRINT("202", [](){ sysio::print((unsigned int)202); });
   CHECK_PRINT("-202", [](){ sysio::print((int)-202); });
   CHECK_PRINT("707", [](){ sysio::print((unsigned long)707); });
   CHECK_PRINT("-707", [](){ sysio::print((long)-707); });
   CHECK_PRINT("909", [](){ sysio::print((unsigned long long)909); });
   CHECK_PRINT("-909", [](){ sysio::print((long long)-909); });
   CHECK_PRINT("404", [](){ sysio::print((uint32_t)404); });
   CHECK_PRINT("-404", [](){ sysio::print((int32_t)-404); });
   CHECK_PRINT("404000000", [](){ sysio::print((uint64_t)404000000); });
   CHECK_PRINT("-404000000", [](){ sysio::print((int64_t)-404000000); });
   CHECK_PRINT("102", [](){ sysio::print((uint128_t)102); });
   CHECK_PRINT("-102", [](){ sysio::print((int128_t)-102); });
   CHECK_PRINT("340282366920938463463374607431768211455",
               [](){ sysio::print(std::numeric_limits<unsigned __int128>::max()); });
   CHECK_PRINT("-170141183460469231731687303715884105728",
               [](){ sysio::print(std::numeric_limits<__int128>::min()); });
   CHECK_PRINT("true", [](){ sysio::print(true); });
   CHECK_PRINT("false", [](){ sysio::print(false); });
   CHECK_PRINT("0.5", [](){ sysio::print(0.5f); });
   CHECK_PRINT("3.14", [](){ sysio::print(3.14); });
   CHECK_PRINT("1.5", [](){ sysio::print(1.5L); });
   CHECK_PRINT("hello", [](){ sysio::print("hello"); });
   CHECK_PRINT("hello", [](){ sysio::print(std::string("hello")); });
   CHECK_PRINT("he", [](){ sysio::printl("hello", 2); });
   CHECK_PRINT("00ff10", [](){ const uint8_t b[] = { 0, 0xff, 0x10 }; sysio::printhex(b, sizeof(b)); });
SYSIO_TEST_END

// print with a type that prints itself, and with bit-fields, which cannot bind to a reference.
SYSIO_TEST_BEGIN(print_overload_test)
   const printable::free_printer fixed{ 7 };
   printable::free_printer       changing{ 8 };
   const printable::both_printer fixed_both{};
   printable::both_printer       changing_both{};
   CHECK_PRINT( "fee=<free 7>", [&](){ sysio::print( "fee=", fixed ); } );
   CHECK_PRINT( "<free 8>!<free 9>", [&](){ sysio::print( changing, '!', printable::free_printer{ 9 } ); } );
   CHECK_PRINT( "a<member>b", [&](){ sysio::print( 'a', member_printer{}, 'b' ); } );
   CHECK_PRINT( "a<free>", [&](){ sysio::print( 'a', fixed_both ); } );
   CHECK_PRINT( "a<member>", [&](){ sysio::print( 'a', changing_both ); } );
   struct { unsigned state : 3; int delta : 5; bool set : 1; } flags{ 5, -3, true };
   CHECK_PRINT( "5", [&](){ sysio::print( flags.state ); } );
   CHECK_PRINT( "-3", [&](){ sysio::print( flags.delta ); } );
   CHECK_PRINT( "true", [&](){ sysio::print( flags.set ); } );
SYSIO_TEST_END

// The print() members of the CDT types.
SYSIO_TEST_BEGIN(print_member_test)
   CHECK_PRINT( "alice", [](){ sysio::name( "alice" ).print(); } );
   CHECK_PRINT( "1.0000 SYS", [](){ sysio::asset( 10000, sysio::symbol( "SYS", 4 ) ).print(); } );
   CHECK_PRINT( "1.0000 SYS@sysio.token", [](){
      sysio::extended_asset( sysio::asset( 10000, sysio::symbol( "SYS", 4 ) ), sysio::name( "sysio.token" ) ).print(); } );
   CHECK_PRINT( "4,SYS", [](){ sysio::symbol( "SYS", 4 ).print(); } );
   CHECK_PRINT( "SYS", [](){ sysio::symbol( "SYS", 4 ).print( false ); } );
   CHECK_PRINT( "SYS", [](){ sysio::symbol_code( "SYS" ).print(); } );
   CHECK_PRINT( "4,SYS@sysio.token", [](){
      sysio::extended_symbol( sysio::symbol( "SYS", 4 ), sysio::name( "sysio.token" ) ).print(); } );
   CHECK_PRINT( "000102", [](){
      const std::array<uint8_t, 3> raw = { 0, 1, 2 };
      sysio::fixed_bytes<3>( raw ).print(); } );
SYSIO_TEST_END

// libc's stdio reaches the console through the prints_l hook and print_fmt, not a removed host function. The macOS
// native tester links the system libc, whose printf does not go through cdt-musl, so printf is checked elsewhere only.
SYSIO_TEST_BEGIN(libc_stdio_test)
   CHECK_PRINT( "hello 5\n", [](){ prints_l( "hello 5\n", 8 ); } );
#ifndef __MACH__
   CHECK_PRINT( "hello 5\n", [](){ printf( "hello %d\n", 5 ); } );
#endif
SYSIO_TEST_END

// Text is measured the way the chain's fmt measures it: precision and width count display columns, so no character is
// cut in half, and a wide character takes two.
SYSIO_TEST_BEGIN(native_utf8_test)
   CHECK_EQUAL( formatted( "{:.1}", "\u00e9clair" ), "\u00e9" )
   CHECK_EQUAL( formatted( "{:.3}|", "\u00e9clair" ), "\u00e9cl|" )
   CHECK_EQUAL( formatted( "[{:>4}]", "\u00e9" ), "[   \u00e9]" )
   CHECK_EQUAL( formatted( "[{:<4}]", "\u6f22" ), "[\u6f22  ]" )
   CHECK_EQUAL( formatted( "[{:.3}]", "\u6f22\u5b57" ), "[\u6f22]" )
   CHECK_EQUAL( formatted( "[{:^5.1}]", "\u6f22" ), "[     ]" )
   CHECK_EQUAL( formatted( "{:\u00e9>3}", 7 ), "\u00e9\u00e97" )
   CHECK_EQUAL( formatted( "{:\u6f22^4}", "ab" ), "\u6f22ab\u6f22" )
   CHECK_EQUAL( formatted( "{:.2}|", "\xffz!" ), "\xffz|" ) // a byte that is not UTF-8 counts as one column
   CHECK_EQUAL( formatted( "{:?}", "\u00e9\x01\xff" ), "\"\u00e9\\x01\\xff\"" )
   CHECK_EQUAL( formatted( "[{:5?}]", 'a' ), "['a'    ]" ) // a char counts as one column even when quoted
   // `?` escapes the characters Unicode does not print, and the escape counts toward the width.
   CHECK_EQUAL( formatted( "{:?}", "a\u2028b" ), "\"a\\u2028b\"" )
   CHECK_EQUAL( formatted( "[{:>10?}]", "\u200b" ), "[  \"\\u200b\"]" )
   CHECK_EQUAL( formatted( "{:?}", "\U000e0001" ), "\"\\U000e0001\"" )
   CHECK_EQUAL( sysio::cdt::format_print_fmt( "{:\xff<3}", packed( 1 ) ),
                "<print_fmt error: invalid UTF-8 in format spec>" )
SYSIO_TEST_END

// The native tester's formatting of the packed arguments.
SYSIO_TEST_BEGIN(native_format_test)
   CHECK_EQUAL( formatted( "{} {} {}", 1, "two", sysio::name( "three" ) ), "1 two three" )
   CHECK_EQUAL( formatted( "{1} {0} {1}", 'a', 'b' ), "b a b" )
   CHECK_EQUAL( formatted( "{{}} {{{}}}", 5 ), "{} {5}" )
   CHECK_EQUAL( formatted( "[{:>6}] [{:<6}] [{:^6}] [{:*^7}]", 42, 42, 42, "ab" ),
                "[    42] [42    ] [  42  ] [**ab***]" )
   CHECK_EQUAL( formatted( "{:+} {: } {:06} {:+06}", 5, 5, -5, 5 ), "+5  5 -00005 +00005" )
   CHECK_EQUAL( formatted( "{:x} {:#X} {:#b} {:o} {:#o} {:c}", 255u, 255u, 5u, 8u, 8u, 65 ), "ff 0XFF 0b101 10 010 A" )
   CHECK_EQUAL( formatted( "{:#x}", std::numeric_limits<unsigned __int128>::max() ), "0xffffffffffffffffffffffffffffffff" )
   {
      // 128-bit decimals around the 64-bit boundary: 2^64 - 1, 2^64, 10^20, and the limits.
      const unsigned __int128 word = std::numeric_limits<uint64_t>::max();
      CHECK_EQUAL( formatted( "{} {}", word, word + 1 ), "18446744073709551615 18446744073709551616" )
      CHECK_EQUAL( formatted( "{:>24}|{:<+24}|", ( word + 1 ) * 5 + 7766279631452241920u, static_cast<__int128>( 0 ) ),
                   "   100000000000000000000|+0                      |" )
      CHECK_EQUAL( formatted( "{:040}", std::numeric_limits<unsigned __int128>::max() ),
                   "0340282366920938463463374607431768211455" )
      CHECK_EQUAL( formatted( "{:d}", std::numeric_limits<__int128>::min() ),
                   "-170141183460469231731687303715884105728" )
   }
   CHECK_EQUAL( formatted( "{:.3f} {:e} {:.2e} {:g} {:.3}", 3.14159, 1234.5, 0.000123, 0.0001, 2.0 / 3 ),
                "3.142 1.234500e+03 1.23e-04 0.0001 0.667" )
   CHECK_EQUAL( formatted( "{} {} {} {}", 0.1, 1e16, 1e15, 1e-5 ), "0.1 1e+16 1000000000000000 1e-05" )
   CHECK_EQUAL( formatted( "{} {}", 1e7f, 1234567.0f ), "1e+07 1234567" )
   CHECK_EQUAL( formatted( "{} {} {}", -0.0, 5e-324, 1.7976931348623157e308 ), "-0 5e-324 1.7976931348623157e+308" )
   CHECK_EQUAL( formatted( "{} {:F}", std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity() ),
                "inf -INF" )
   CHECK_EQUAL( formatted( "{}", 1.5L ), "1.5" )
   // An f128 argument is binary128 on every target: 1.5, then -2.
   CHECK_EQUAL( sysio::cdt::format_print_fmt( "{} {}",
                   tag( print_arg_tag::f128 ) + std::string( 13, '\0' ) + bytes( { 0x80, 0xff, 0x3f } ) +
                   tag( print_arg_tag::f128 ) + std::string( 14, '\0' ) + bytes( { 0x00, 0xc0 } ) ), "1.5 -2" )
   CHECK_EQUAL( formatted( "{:.2} {:?} {:?}", "hello", "a\"b\n", 'q' ), "he \"a\\\"b\\n\" 'q'" )
   CHECK_EQUAL( formatted( "{} {:d} {:>5}", true, false, true ), "true 0  true" )
   CHECK_EQUAL( formatted( "{:04}|{:06}|{:<06}", true, false, true ), "true|0false|true  " ) // `0` pads text too
   CHECK_EQUAL( formatted( "{:c}|{:04c}|{:<3c}|{:c}", 255, 65, 65, 0 ), "\xff|000A|A  |"s + '\0' )
   CHECK_EQUAL( formatted( "{:c}{:c}", static_cast<__int128>( 66 ), static_cast<unsigned __int128>( 67 ) ), "BC" )
   {
      // `c` takes an integer from 0 to 255; any other prints only the marker.
      const std::string marker = "<print_fmt error: {:c} needs an integer in [0, 255]>";
      CHECK_EQUAL( formatted( "{}{:c}", 1, 256 ), marker )
      CHECK_EQUAL( formatted( "{:c}", -1 ), marker )
      CHECK_EQUAL( formatted( "{:c}", uint64_t{ 321 } ), marker )
      CHECK_EQUAL( formatted( "{:c}", static_cast<__int128>( -1 ) ), marker )
      CHECK_EQUAL( formatted( "{:c}", static_cast<unsigned __int128>( 256 ) ), marker )
   }
   // A quoted char above 0x7f prints as an escape on every target, with the field's width and alignment.
   CHECK_EQUAL( formatted( "{:?}|{:>3?}|{:*<3?}|{:?}", '\xa1', '\x80', '\xff', '\x7f' ),
                "'\\xa1'|  '\\x80'|'\\xff'**|'\\x7f'" ) // a quoted char counts as one column
   CHECK_EQUAL( formatted( "{:d} {:#x} {:04d}", '\xff', '\xff', 'A' ), "255 0xff 0065" ) // a char is unsigned
   CHECK_EQUAL( formatted( "{:a}", 1.5 ), "0x1.8p+0" )
   CHECK_EQUAL( formatted( "{:{}}|{:.{}f}", 7, 4, 1.25, 1 ), "   7|1.2" )
   CHECK_EQUAL( formatted( "{:L}", 1000 ), "1000" ) // the locale flag is dropped
   {
      const std::array<uint8_t, 4> raw = { 0xde, 0xad, 0xbe, 0xef };
      CHECK_EQUAL( formatted( "{} {:>10}", sysio::fixed_bytes<4>( raw ), sysio::fixed_bytes<4>( raw ) ),
                   "deadbeef   deadbeef" )
   }

   // A format the compile-time check does not see fails on the console, not in the action. The chain, and so the
   // tester, checks every field's shape, width and precision before it prints anything; fmt finds the other errors on
   // the way.
   using sysio::runtime_format;
   CHECK_EQUAL( formatted( runtime_format( "{:>4}" ), 1 ), "   1" )
   CHECK_EQUAL( formatted( runtime_format( "a {} {" ), 1 ), "<print_fmt error: invalid replacement field>" )
   CHECK_EQUAL( formatted( runtime_format( "{} }" ), 1 ), "<print_fmt error: unmatched '}' in format string>" )
   CHECK_EQUAL( formatted( runtime_format( "{} {}" ), 1 ), "1 <print_fmt error: argument not found>" )
   CHECK_EQUAL( formatted( runtime_format( "{:d}" ), "s" ), "<print_fmt error: invalid format specifier>" )
   CHECK_EQUAL( formatted( runtime_format( "{0} {}" ), 1, 2 ),
                "1 <print_fmt error: cannot switch from manual to automatic argument indexing>" )
   CHECK_EQUAL( formatted( runtime_format( "{:2000}" ), 1 ),
                "<print_fmt error: width, precision or argument id above 1024>" )
   CHECK_EQUAL( formatted( runtime_format( "{:.}" ), 1.5 ), "<print_fmt error: expected a precision after '.'>" )
   CHECK_EQUAL( formatted( runtime_format( "{:p}" ), 1 ), "<print_fmt error: unsupported format spec>" )
SYSIO_TEST_END

// Malformed packed arguments, which only a hand-built call can produce.
SYSIO_TEST_BEGIN(native_bad_args_test)
   using sysio::cdt::format_print_fmt;
   // A dynamic width or precision is an integer of up to 64 bits, as on the chain.
   const std::string_view bad_count =
      "<print_fmt error: dynamic width or precision must be an integer in [0, 1024]>";
   CHECK_EQUAL( format_print_fmt( "{:.2}", packed( true ) ), "<print_fmt error: invalid format specifier>" )
   CHECK_EQUAL( formatted( "{:{}}", 7, 3 ), "  7" )
   CHECK_EQUAL( formatted( "{:.{}}", "abc", 2u ), "ab" )
   CHECK_EQUAL( formatted( "{:{}}", 7, static_cast<__int128>( 3 ) ), bad_count )
   CHECK_EQUAL( formatted( "{:{}}", 7, static_cast<unsigned __int128>( 3 ) ), bad_count )
   CHECK_EQUAL( formatted( "{:.{}}", "abc", static_cast<__int128>( 2 ) ), bad_count )
   CHECK_EQUAL( formatted( "{:.{}}", "abc", static_cast<unsigned __int128>( 2 ) ), bad_count )
   CHECK_EQUAL( format_print_fmt( "{}", bytes( { 12 } ) ), "<print_fmt error: unknown argument tag 12>" )
   CHECK_EQUAL( format_print_fmt( "{}", tag( print_arg_tag::u64 ) + bytes( { 1, 2 } ) ),
                "<print_fmt error: truncated arguments>" )
   CHECK_EQUAL( format_print_fmt( "{}", tag( print_arg_tag::string ) + bytes( { 5 } ) + "ab" ),
                "<print_fmt error: truncated arguments>" )
   CHECK_EQUAL( format_print_fmt( "{}", tag( print_arg_tag::boolean ) + bytes( { 2 } ) ),
                "<print_fmt error: bool argument must be 0 or 1, got 2>" )
   // A string length is a varuint32: at most five bytes, and compared in full with what follows it.
   const std::string string_tag = tag( print_arg_tag::string );
   CHECK_EQUAL( format_print_fmt( "{}", string_tag + bytes( { 0x80, 0x80, 0x80, 0x80, 0x80, 0 } ) ),
                "<print_fmt error: argument length is not a varuint32>" )
   CHECK_EQUAL( format_print_fmt( "{}", string_tag + bytes( { 0x81, 0x80, 0x80, 0x80, 0x10 } ) + "a" ),
                "<print_fmt error: truncated arguments>" )
   CHECK_EQUAL( format_print_fmt( "{}", string_tag + bytes( { 0x81, 0x80, 0x80, 0x80, 0 } ) + "a" ), "a" )
   {
      std::string many;
      for ( int i = 0; i < 129; ++i ) many += tag( print_arg_tag::character ) + "c";
      CHECK_EQUAL( format_print_fmt( "{}", many ), "<print_fmt error: more than 128 arguments>" )
   }
   {
      // 2049 bytes = varuint32 0x81 0x10.
      const std::string big( 2 * 1024 + 1, '\x01' );
      CHECK_EQUAL( format_print_fmt( "{}", tag( print_arg_tag::bytes ) + bytes( { 0x81, 0x10 } ) + big ),
                   "<print_fmt error: bytes arguments above 2048 bytes in total>" )
      // The cap is on all bytes arguments together: two of 1025 bytes (varuint32 0x81 0x08) pass it.
      const std::string half( 1024 + 1, '\x01' );
      const std::string arg = tag( print_arg_tag::bytes ) + bytes( { 0x81, 0x08 } ) + half;
      CHECK_EQUAL( format_print_fmt( "{}{}", arg + arg ),
                   "<print_fmt error: bytes arguments above 2048 bytes in total>" )
   }
   const std::string work_marker = "<print_fmt error: quoted text and float digits above 4096 bytes in total>";
   {
      // A field that quotes text counts all of it, twice with a width or a precision: at most 4 KiB in one call.
      // wire-sysio's print_fmt_tests has the same cases.
      const std::string arg = tag( print_arg_tag::string ) + bytes( { 64 } ) + std::string( 64, 'w' );
      std::string format, text;
      for ( int i = 0; i < 32; ++i ) { format += "{0:.2?}"; text += "\"w"; }
      CHECK_EQUAL( format_print_fmt( format, arg ), text )
      CHECK_EQUAL( format_print_fmt( format + "{0:.2?}", arg ), work_marker )
      CHECK_EQUAL( format_print_fmt( format + "{0:1?}", arg ), work_marker )
      CHECK_EQUAL( format_print_fmt( format + "{0:.2}{0:1}", arg ), text + "ww" + std::string( 64, 'w' ) )
      std::string empty_quotes;
      for ( int i = 0; i < 31; ++i ) empty_quotes += "{0:.0?}";
      const std::string quoted = "\"" + std::string( 64, 'w' ) + "\"";
      CHECK_EQUAL( format_print_fmt( empty_quotes + "{0:?}{0:?}", arg ), quoted + quoted )
      CHECK_EQUAL( format_print_fmt( empty_quotes + "{0:?}{0:?}{0:?}", arg ), work_marker )
      // A width alone also makes a quoted field count twice.
      CHECK_EQUAL( format_print_fmt( empty_quotes + "{0:1?}", arg ), quoted )
      CHECK_EQUAL( format_print_fmt( empty_quotes + "{0:1?}{0:?}", arg ), work_marker )
      // A text longer than the output limit counts as 4 KiB, so one field can still quote its start without a width
      // or precision; text of 2 KiB is the most a quoted field with one takes. 5000 = varuint32 0x88 0x27,
      // 2048 = 0x80 0x10, 2049 = 0x81 0x10.
      const std::string longer = tag( print_arg_tag::string ) + bytes( { 0x88, 0x27 } ) + std::string( 5000, 'w' );
      const std::string output_marker = "<print_fmt error: output above 4096 bytes>";
      CHECK_EQUAL( format_print_fmt( "{:?}", longer ),
                   "\"" + std::string( 4096 - output_marker.size() - 1, 'w' ) + output_marker )
      CHECK_EQUAL( format_print_fmt( "{:.3?}", longer ), work_marker )
      const std::string half = tag( print_arg_tag::string ) + bytes( { 0x80, 0x10 } ) + std::string( 2048, 'w' );
      CHECK_EQUAL( format_print_fmt( "{:.3?}", half ), "\"ww" )
      CHECK_EQUAL( format_print_fmt( "{:.3?}", tag( print_arg_tag::string ) + bytes( { 0x81, 0x10 } ) +
                                                  std::string( 2049, 'w' ) ), work_marker )
   }
   {
      // A floating-point field counts its precision toward the same limit, whether it is literal or dynamic: four
      // fields of 1024 digits reach it. wire-sysio's print_fmt_tests has the same cases.
      const std::string& marker = work_marker;
      const std::string quad = tag( print_arg_tag::f128 ) + std::string( 14, '\0' ) + bytes( { 0xff, 0x3f } ); // 1.0
      for ( const std::string& number : { packed( 1.0f ), packed( 1.0 ), quad } ) {
         const std::string args = number + packed( uint64_t{ 1024 } ) + packed( "ab" );
         CHECK_EQUAL( format_print_fmt( "{0:.1024}{0:.1024}{0:.1024}{0:.{1}}", args ), "1111" )
         CHECK_EQUAL( format_print_fmt( "{0:.1024}{0:.1024}{0:.1024}{0:.{1}}{0:.1}", args ), marker )
         CHECK_EQUAL( format_print_fmt( "{0:.1024}{0:.1024}{0:.1024}{0:.1023}{2:.1?}", args ), marker )
         CHECK_EQUAL( format_print_fmt( "{0:.1024}{0:.1024}{0:.1024}{0:.{1}}{0}{2:.1}", args ), "11111a" )
         // In `f` notation the digits before the point count too, and a field without a precision counts 6.
         CHECK_EQUAL( format_print_fmt( "{0:.1024}{0:.1024}{0:.1024}{0:.1017}{0:f}{0:e}", args ), "11111.0000001.000000e+00" )
         CHECK_EQUAL( format_print_fmt( "{0:.1024}{0:.1024}{0:.1024}{0:.1017}{0:F}", args ), "11111.000000" )
         CHECK_EQUAL( format_print_fmt( "{0:.1024}{0:.1024}{0:.1024}{0:.1018}{0:f}", args ), marker )
         CHECK_EQUAL( format_print_fmt( "{0:.1024}{0:.1024}{0:.1024}{0:.1022}{0:.0f}{0:.0F}", args ), "111111" )
         CHECK_EQUAL( format_print_fmt( "{0:.1024}{0:.1024}{0:.1024}{0:.1023}{0:.0f}{0:.0F}", args ), marker )
      }
      // 1e308 has 309 digits before the point: thirteen `{:.0f}` fields count 4017, fourteen 4326.
      const std::string big = packed( 1e308 );
      std::string format;
      for ( int i = 0; i < 13; ++i ) format += "{0:.0f}";
      CHECK_EQUAL( format_print_fmt( format, big ).size(), 13u * 309u )
      const auto no_marker = []( const std::string& out ) { return out.find( "<print_fmt error" ) == std::string::npos; };
      CHECK_EQUAL( format_print_fmt( format + "{0:.0f}", big ), marker )
      CHECK_EQUAL( no_marker( format_print_fmt( "{0:.1000f}{0:.1000f}{0:.1000f}{0:.1000f}", packed( 1.0 ) ) ), true )
      CHECK_EQUAL( format_print_fmt( "{0:.1000f}{0:.1000f}{0:.1000f}{0:.1000f}", packed( 1e30 ) ), marker )
      // The largest float has 39, and infinity none.
      const std::string with_float = packed( 1.0 ) + packed( std::numeric_limits<float>::max() );
      CHECK_EQUAL( no_marker( format_print_fmt( "{0:.1024}{0:.1024}{0:.1024}{1:.985f}", with_float ) ), true )
      CHECK_EQUAL( format_print_fmt( "{0:.1024}{0:.1024}{0:.1024}{1:.986f}", with_float ), marker )
      CHECK_EQUAL( format_print_fmt( "{0:.1024}{0:.1024}{0:.1024}{0:.1024f}",
                                     packed( std::numeric_limits<double>::infinity() ) ), "infinfinfinf" )
   }
   {
      const std::string at_cap( 4 * 1024, 'f' );
      CHECK_EQUAL( format_print_fmt( at_cap, "" ), at_cap )
      CHECK_EQUAL( format_print_fmt( at_cap + "f", "" ), "<print_fmt error: format string above 4096 bytes>" )
   }
   {
      // Output stops at 4 KiB, the marker included: a string that does not fit prints its start.
      const std::string marker = "<print_fmt error: output above 4096 bytes>";
      const std::string cut    = std::string( 4 * 1024 - marker.size(), 'w' ) + marker;
      // 5000 = varuint32 0x88 0x27, 1000 = 0xe8 0x07.
      const std::string long_arg = tag( print_arg_tag::string ) + bytes( { 0x88, 0x27 } ) + std::string( 5000, 'w' );
      const std::string arg      = tag( print_arg_tag::string ) + bytes( { 0xe8, 0x07 } ) + std::string( 1000, 'w' );
      CHECK_EQUAL( format_print_fmt( "{}", long_arg ), cut )
      CHECK_EQUAL( format_print_fmt( "{:>10}", long_arg ), cut )
      CHECK_EQUAL( format_print_fmt( "{0}{0}{0}{0}{0}", arg ), cut )
   }
   {
      // A field that fails once the text has reached the limit: the text is cut to leave room for the marker.
      const std::string half( 2 * 1024, 'w' ); // 2048 = varuint32 0x80 0x10
      const std::string arg = tag( print_arg_tag::string ) + bytes( { 0x80, 0x10 } ) + half;
      CHECK_EQUAL( format_print_fmt( "{0}{0}", arg ), half + half )
      const std::string marker = "<print_fmt error: argument not found>";
      CHECK_EQUAL( format_print_fmt( "{0}{0}{1}", arg ), std::string( 4 * 1024 - marker.size(), 'w' ) + marker )
   }
SYSIO_TEST_END

// A failed call releases its memory, whether the tester, fmt or the output limit fails it.
SYSIO_TEST_BEGIN(native_failure_memory_test)
   using sysio::cdt::format_print_fmt;
   const std::string text( 1000, 'm' );
   const std::array<std::pair<std::string, std::string>, 5> failures = { {
      { text + " {}", "" },                                     // fmt finds no argument
      { text + " {:d}", packed( text ) },                       // fmt refuses the spec
      { text + " {:2000}", packed( 1 ) },                       // a limit of the format
      { text, packed( text ) + "\x7f" },                        // a bad argument
      { std::string( 4 * 1024 - 20, 'm' ) + "{0:.1000f}{0}", packed( 0.1 ) } } }; // the output limit, inside a number
   for ( const auto& [format, args] : failures ) {
      const int64_t before = live_blocks;
      for ( int i = 0; i < 3; ++i )
         CHECK_EQUAL( format_print_fmt( format, args ).find( "<print_fmt error: " ) != std::string::npos, true )
      CHECK_EQUAL( live_blocks, before )
   }
SYSIO_TEST_END

int main(int argc, char** argv) {
   bool verbose = false;
   if( argc >= 2 && std::strcmp( argv[1], "-v" ) == 0 ) {
      verbose = true;
   }
   silence_output(!verbose);

   SYSIO_TEST(pack_layout_test);
   SYSIO_TEST(print_fmt_call_test);
   SYSIO_TEST(print_whole_test);
   SYSIO_TEST(print_call_test);
   SYSIO_TEST(print_value_test);
   SYSIO_TEST(print_overload_test);
   SYSIO_TEST(print_member_test);
   SYSIO_TEST(native_utf8_test);
   SYSIO_TEST(libc_stdio_test);
   SYSIO_TEST(native_format_test);
   SYSIO_TEST(native_bad_args_test);
   SYSIO_TEST(native_failure_memory_test);
   return has_failed();
}
