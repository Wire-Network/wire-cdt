/**
 *  @file
 *  @copyright defined in sysio.cdt/LICENSE.txt
 */

#include <array>
#include <deque>
#include <list>
#include <set>
#include <string>
#include <vector>

#include <magic_enum/magic_enum.hpp>

#include <sysio/tester.hpp>
#include <sysio/binary_extension.hpp>
#include <sysio/crypto.hpp>
#include <sysio/datastream.hpp>
#include <sysio/ignore.hpp>
#include <sysio/symbol.hpp>

#include "../optional_datastream.hpp"

using std::array;
using std::begin;
using std::deque;
using std::end;
using std::fill;
using std::list;
using std::map;
using std::optional;
using std::pair;
using std::set;
using std::string;
using std::tuple;
using std::variant;
using std::vector;

using sysio::binary_extension;
using sysio::datastream;
using sysio::fixed_bytes;
using sysio::ignore;
using sysio::ignore_wrapper;
using sysio::pack;
using sysio::pack_size;
using sysio::ecc_public_key;
using sysio::public_key;
using sysio::ecc_signature;
using sysio::signature;
using sysio::symbol;
using sysio::symbol_code;
using sysio::unpack;

// This data structure (which cannot be defined within a test macro block) needs both a default and a
// user-defined constructor for a specific `binary extension` test
struct be_test {
   be_test() : val{42} {}
   be_test(int i) : val{i} {}
   int val;
   SYSLIB_SERIALIZE( be_test, (val) )
};

// Definitions in `sysio.cdt/libraries/sysio/datastream.hpp`
SYSIO_TEST_BEGIN(datastream_test)
   static constexpr uint16_t buffer_size{256};
   char datastream_buffer[buffer_size]{}; // Buffer for the datastream to point to
   char buffer[buffer_size]; // Buffer to compare `datastream_buffer` with

   unsigned char j{0};
   for(int i{0}; i < buffer_size; ++i) // Fill the char array `datastream_buffer` with all 256 ASCII characters
      datastream_buffer[i] = j++;

   /// datastream(T, size_t)
   datastream<char*> ds{datastream_buffer, buffer_size};

   // inline void skip(size_t)
   ds.skip(1);
   CHECK_EQUAL( ds.pos(), datastream_buffer+1 )
   ds.skip(-1);
   CHECK_EQUAL( ds.pos(), datastream_buffer )

   // inline bool read(char*, size_t)
   CHECK_EQUAL( ds.read(buffer, 256), true )
   CHECK_EQUAL( memcmp(buffer, datastream_buffer, 256), 0)

   CHECK_ASSERT( "datastream attempted to read past the end", ([&]() {ds.read(buffer, 1);}) )

   // T pos()const
   CHECK_EQUAL( ds.pos(), datastream_buffer+256 )

   // inline bool seekp(size_t)
   ds.seekp(0);
   CHECK_EQUAL( ds.pos(), datastream_buffer )

   // inline bool write(const char*, size_t)
   fill(begin(buffer), end(buffer), 1); // Fill `buffer` with a new set of values

   CHECK_EQUAL( ds.write(buffer, 256), true )
   CHECK_EQUAL( memcmp(buffer, datastream_buffer, 256), 0 )

   CHECK_ASSERT( "datastream attempted to write past the end", ([&]() {ds.write(buffer, 1);}) )

   // A byte count past INT32_MAX is checked whole through both overloads, before any copy
   datastream<char*> one_byte{datastream_buffer, 1};
   for (const size_t oversized : {size_t{1} << 31, (size_t{1} << 32) + 1}) {
      CHECK_ASSERT( "datastream attempted to write past the end", ([&]() {one_byte.write(buffer, oversized);}) )
      CHECK_ASSERT( "datastream attempted to write past the end",
                    ([&]() {one_byte.write(static_cast<const void*>(buffer), oversized);}) )
   }
   CHECK_EQUAL( one_byte.tellp(), 0 )

   // inline bool put(char)
   ds.seekp(0);
   CHECK_EQUAL( ds.put('c'), true )
   *buffer = 'c';
   CHECK_EQUAL( memcmp(buffer, datastream_buffer, 256), 0 )

   ds.seekp(256);
   CHECK_ASSERT( "put", ([&]() {ds.put('c');}) )

   // inline bool get(unsigned char&)
   unsigned char uch{};

   ds.seekp(0);
   CHECK_EQUAL( ds.get(uch), true )
   CHECK_EQUAL( uch, 'c' )

   // inline bool get(char&)
   char ch{};

   ds.seekp(0);
   CHECK_EQUAL( ds.get(ch), true )
   CHECK_EQUAL( ch, 'c' )

   // inline bool valid()const
   ds.seekp(256);
   CHECK_EQUAL( ds.valid(), true )

   ds.seekp(257);
   CHECK_EQUAL( ds.valid(), false )

   // inline size_t tellp()const
   ds.seekp(0);
   CHECK_EQUAL( ds.tellp(), 0 )
   ds.seekp(256);
   CHECK_EQUAL( ds.tellp(), 256 )
   ds.seekp(257);
   CHECK_EQUAL( ds.tellp(), 257 )

   //inline size_t remaining()const
   ds.seekp(0);
   CHECK_EQUAL( ds.remaining(), 256 )
   ds.seekp(256);
   CHECK_EQUAL( ds.remaining(), 0 )
   ds.seekp(257);
   CHECK_EQUAL( ds.remaining(), -1)
SYSIO_TEST_END

// Definitions in `sysio.cdt/libraries/sysio/datastream.hpp`
SYSIO_TEST_BEGIN(datastream_specialization_test)
   static constexpr uint16_t buffer_size{256};
   char datastream_buffer[buffer_size]{}; // Buffer for the datastream to point to
   char buffer[buffer_size]; // Buffer to compare `datastream_buffer` with

   unsigned char j{0};
   for(int i{0}; i < buffer_size; ++i) // Fill the char array `datastream_buffer` with all all 256 ASCII characters
      datastream_buffer[i] = j++;

   /// datastream(T, size_t)
   datastream<size_t> ds{buffer_size};

   // inline void skip(size_t)
   // inline size_t tellp()const
   CHECK_EQUAL( ds.skip(0), true)
   CHECK_EQUAL( ds.tellp(), 256)

   CHECK_EQUAL( ds.skip(1), true)
   CHECK_EQUAL( ds.tellp(), 257)

   CHECK_EQUAL( ds.skip(255), true)
   CHECK_EQUAL( ds.tellp(), 512)

   CHECK_EQUAL( ds.skip(1028), true)
   CHECK_EQUAL( ds.tellp(), 1540)

   // inline bool seekp(size_t)
   ds.seekp(0);
   CHECK_EQUAL( ds.tellp(), 0)

   // inline bool write(const char*,size_t)
   CHECK_EQUAL( ds.write(buffer, 256), true )
   CHECK_EQUAL( ds.tellp(), 256 )

   CHECK_EQUAL( ds.write(buffer, 1), true )
   CHECK_EQUAL( ds.tellp(), 257 )

   // inline bool put(char)
   char ch{'c'};

   ds.seekp(0);
   CHECK_EQUAL( ds.put(ch), true )
   CHECK_EQUAL( ds.tellp(), 1 )

   // inline bool valid()
   ds.seekp(0);
   CHECK_EQUAL( ds.valid(), true )

   ds.seekp(1);
   CHECK_EQUAL( ds.valid(), true )

   ds.seekp(256);
   CHECK_EQUAL( ds.valid(), true )

   ds.seekp(257);
   CHECK_EQUAL( ds.valid(), true )

   // inline size_t remaining()
   ds.seekp(0);
   CHECK_EQUAL( ds.remaining(), 0 )

   ds.seekp(1);
   CHECK_EQUAL( ds.remaining(), 0 )

   ds.seekp(256);
   CHECK_EQUAL( ds.remaining(), 0 )

   ds.seekp(257);
   CHECK_EQUAL( ds.remaining(), 0 )
SYSIO_TEST_END

// Definitions in `sysio.cdt/libraries/sysio/datastream.hpp`
SYSIO_TEST_BEGIN(datastream_stream_test)
   static constexpr uint16_t buffer_size{256};
   char datastream_buffer[buffer_size]; // Buffer for the datastream to point to

   datastream<const char*> ds{datastream_buffer, buffer_size};

   // -------------
   // T (primitive)
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static constexpr int cprim{10};
   int prim{};
   ds << cprim;
   ds.seekp(0);
   ds >> prim;
   CHECK_EQUAL( cprim, prim )

   // -----------------
   // T (non-primitive)
   struct non_prim_test {
      int val;
   };

   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static constexpr non_prim_test cnonprim{10};
   non_prim_test nonprim{};
   ds << cnonprim;
   ds.seekp(0);
   ds >> nonprim;
   CHECK_EQUAL( cnonprim.val, nonprim.val )

   // ---------------
   // T[] (primitive)
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static constexpr int cprim_array[10]{0,1,2,3,4,5,6,7,8,9};
   int prim_array[10]{};
   ds << cprim_array;
   CHECK_EQUAL( ds.tellp(), 41 )

   ds.seekp(0);
   ds >> prim_array;
   CHECK_EQUAL( memcmp(cprim_array, prim_array, 10), 0 )

   ds.seekp(1);
   fill(begin(prim_array), end(prim_array), 0);
   CHECK_ASSERT( "T[] size and unpacked size don't match", [&](){ds >> prim_array;} )

   // -------------------
   // T[] (non-primitive)
   struct non_prim_array_test {
      int val;
   };

   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static constexpr non_prim_array_test cnon_prim_array[10]{0,1,2,3,4,5,6,7,8,9};
   non_prim_array_test non_prim_array[10]{};
   ds << cnon_prim_array;
   CHECK_EQUAL( ds.tellp(), 41 )

   ds.seekp(0);
   ds >> non_prim_array;
   CHECK_EQUAL( memcmp(cnon_prim_array, non_prim_array, 10), 0 )

   ds.seekp(1);
   fill(begin(non_prim_array), end(non_prim_array), non_prim_array_test{});
   CHECK_ASSERT( "T[] size and unpacked size don't match", [&](){ds >> non_prim_array;} )

   // ----
   // bool
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static constexpr bool cboolean{true};
   bool boolean{};
   ds << cboolean;
   ds.seekp(0);
   ds >> boolean;
   CHECK_EQUAL( cboolean, boolean )

   // ----------
   // std::array
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static constexpr array<char, 9> carr{'a','b','c','d','e','f','g','h','i'};
   array<char, 9> arr{};
   ds << carr;
   ds.seekp(0);
   ds >> arr;
   CHECK_EQUAL( carr, arr )

   // ----------
   // std::deque
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   const deque<char> cd{'a','b','c','d','e','f','g','h','i' };
   deque<char> d{};
   ds << cd;
   ds.seekp(0);
   ds >> d;
   CHECK_EQUAL( cd, d )

   // ---------
   // std::list
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static const list<char> cl{'a','b','c','d','e','f','g','h','i' };
   list<char> l{};
   ds << cl;
   ds.seekp(0);
   ds >> l;
   CHECK_EQUAL( cl, l )

   // --------
   // std::map
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static const map<char,int> cm{{'a',97}, {'b',98}, {'c',99}, {'d',100}};
   map<char,int> m{};
   ds << cm;
   ds.seekp(0);
   ds >> m;
   CHECK_EQUAL( cm, m )

   // -------------
   // std::optional
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   for (const auto& expected : optional_datastream::sequence)
      ds << expected.value;
   ds.seekp(0);
   optional<uint8_t> decoded;
   for (const auto& expected : optional_datastream::sequence) {
      ds >> decoded;
      CHECK_EQUAL( decoded, expected.value )
      CHECK_EQUAL( ds.tellp(), expected.end_position )
   }

   // ---------
   // std::pair
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static const pair<char, int> cp{'c', 42};
   pair<char, int> p{};
   ds << cp;
   ds.seekp(0);
   ds >> p;
   CHECK_EQUAL( cp, p )

   // --------
   // std::set
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static const set<char> cs{'a','b','c','d','e','f','g','h','i'};
   set<char> s{};
   ds << cs;
   ds.seekp(0);
   ds >> s;
   CHECK_EQUAL( cs, s )

   // -----------
   // std::string
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static const string cstr {"abcdefghi"};
   string str{};
   ds << cstr;
   ds.seekp(0);
   ds >> str;
   CHECK_EQUAL( cstr, str )

   // -----------
   // std::basic_string<uint8_t>
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static const std::basic_string<uint8_t> inputBasicString {0, 1, 2, 3, 128, 255};
   std::basic_string<uint8_t> outputBasicString{};
   ds << inputBasicString;
   /// Byte strings retain the same length-prefixed wire encoding through the generic overload.
   constexpr uint8_t expectedByteString[] {6, 0, 1, 2, 3, 128, 255};
   CHECK_EQUAL( ds.tellp(), sizeof(expectedByteString) )
   CHECK_EQUAL( memcmp(datastream_buffer, expectedByteString, sizeof(expectedByteString)), 0 )
   ds.seekp(0);
   ds >> outputBasicString;
   CHECK_EQUAL( inputBasicString, outputBasicString )

   // -----------
   // empty std::basic_string
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static const std::basic_string<uint8_t> emptyBasicString;
   ds << emptyBasicString;
   CHECK_EQUAL( ds.tellp(), 1 )
   CHECK_EQUAL( datastream_buffer[0], 0 )
   ds.seekp(0);
   ds >> outputBasicString;
   CHECK_EQUAL( emptyBasicString, outputBasicString )

   // -----------
   // std::basic_string<wchar_t>
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static const std::basic_string<wchar_t> inputWideBasicString {L'\x3b1', L'\x3b2'};
   std::basic_string<wchar_t> outputWideBasicString{};
   ds << inputWideBasicString;
   ds.seekp(0);
   ds >> outputWideBasicString;
   CHECK_EQUAL( inputWideBasicString, outputWideBasicString )

   // ----------
   // std::tuple
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static const tuple<string,int,char> ctup{"abcefghi",42,'a'};
   tuple<string,int,char> tup{};
   ds << ctup;
   ds.seekp(0);
   ds >> tup;
   CHECK_EQUAL( ctup, tup )

   // ------------
   // std::variant
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static const variant<int, char> cv{1024};
   variant<int, char> v{};
   ds << cv;
   ds.seekp(0);
   ds >> v;
   CHECK_EQUAL( cv, v )

   // -----------
   // std::vector
   struct vec_test {
      char val;
   };

   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static const vector<vec_test> cvec{{'a'},{'b'},{'c'},{'d'},{'e'},{'f'},{'g'},{'h'},{'i'}};
   vector<vec_test> vec{};
   ds << cvec;
   ds.seekp(0);
   ds >> vec;

   for (int i{0}; i < cvec.size(); ++i) {
      CHECK_EQUAL( cvec[i].val, vec[i].val )
   }

   // -----------------
   // std::vector<char>
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static const vector<char> cchar_vec{'a','b','c','d','e','f','g','h','i'};
   vector<char> char_vec{};
   ds << cchar_vec;
   ds.seekp(0);
   ds >> char_vec;
   CHECK_EQUAL( cchar_vec, char_vec )

   // -----------------------
   // sysio::binary_extension
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static const binary_extension<char> cbe_char{'c'};
   binary_extension<char> cb_char{};
   ds << cbe_char;
   ds.seekp(0);
   ds >> cb_char;
   CHECK_EQUAL( cbe_char.value(), cb_char.value() )

   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   binary_extension<int> be_int0{};
   binary_extension<int> be_int1{};
   ds << be_int0.value_or(42);
   ds.seekp(0);
   ds >> be_int1;
   CHECK_EQUAL( be_int1.value(), 42 )

   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static const be_test be_default{}; // Default constructing object
   static const binary_extension<be_test> cbe_test{be_default};
   binary_extension<be_test> cb_test{};
   ds << cbe_test;
   ds.seekp(0);
   ds >> cb_test;
   CHECK_EQUAL( cbe_test.value().val, cb_test.value().val )

   ds.seekp(256);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   binary_extension<be_test> be_default_test{};
   ds >> be_default_test;
   CHECK_EQUAL( 42, be_default_test.value_or().val )

   // ------------------
   // sysio::fixed_bytes
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static const fixed_bytes<32> cfb{fixed_bytes<32>::make_from_word_sequence<uint64_t>(1ULL,2ULL,3ULL,4ULL)};
   fixed_bytes<32> fb{};
   ds << cfb;
   ds.seekp(0);
   ds >> fb;
   CHECK_EQUAL( cfb, fb )

   // -------------
   // sysio::ignore
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static const ignore<char> cig{};
   ignore<char> ig;
   ds << cig;
   CHECK_EQUAL( ds.tellp(), 0 )
   ds >> ig;
   CHECK_EQUAL( ds.tellp(), 0 )

   // ---------------------
   // sysio::ignore_wrapper
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static const ignore_wrapper<char> cigw{'c'};
   char igw;
   ds << cigw;
   ds.seekp(0);
   ds >> igw;
   CHECK_EQUAL( cigw.value, igw )

   // -----------------
   // sysio::public_key
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static const public_key cpubkey(std::in_place_index<0>,ecc_public_key{'a','b','c','d','e','f','g','h','i'});
   public_key pubkey{};
   ds << cpubkey;
   ds.seekp(0);
   ds >> pubkey;
   CHECK_EQUAL( cpubkey, pubkey )

   // ----------------
   // sysio::signature
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static const signature csig(std::in_place_index<0>,ecc_signature{'a','b','c','d','e','f','g','h','i'});
   signature sig{};
   ds << csig;
   ds.seekp(0);
   ds >> sig;
   CHECK_EQUAL( csig, sig )

   // -------------
   // sysio::symbol
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static const symbol csym_no_prec{"SYMBOLL", 0};
   symbol sym{};
   ds << csym_no_prec;
   ds.seekp(0);
   ds >> sym;
   CHECK_EQUAL( csym_no_prec, sym )

   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static const symbol csym_prec{"SYMBOLL", 255};
   ds << csym_prec;
   ds.seekp(0);
   ds >> sym;
   CHECK_EQUAL( csym_prec, sym )

   // ------------------
   // sysio::symbol_code
   ds.seekp(0);
   fill(begin(datastream_buffer), end(datastream_buffer), 0);
   static const symbol_code csc{"SYMBOLL"};
   symbol_code sc{};
   ds << csc;
   ds.seekp(0);
   ds >> sc;
   CHECK_EQUAL( csc, sc )
SYSIO_TEST_END

/// Packs each element of \p values on its own: the encoding a std::array must keep byte for byte.
template<typename T, std::size_t N>
vector<char> pack_each_element(const array<T, N>& values) {
   vector<char> packed;
   for (const T& value : values) {
      const vector<char> element = pack(value);
      packed.insert(packed.end(), element.begin(), element.end());
   }
   return packed;
}

/// An enum without its own overloads: a std::array of it packs each element through the primitive overload.
enum class array_color : uint16_t { red = 1, green = 0x0203, blue = 0xffff };

/// An enum with its own one-byte overloads, which a std::array of it must call for each element.
enum class narrow_level : uint32_t { low = 1, high = 2 };

/// Packs a narrow_level as one byte.
template<typename Stream>
datastream<Stream>& operator<<(datastream<Stream>& ds, const narrow_level& level) {
   return ds << uint8_t(magic_enum::enum_integer(level));
}

/// Unpacks a narrow_level from one byte, rejecting a value that names no level.
template<typename Stream>
datastream<Stream>& operator>>(datastream<Stream>& ds, narrow_level& level) {
   uint8_t raw{};
   ds >> raw;
   const std::optional<narrow_level> parsed = magic_enum::enum_cast<narrow_level>(raw);
   sysio::check(parsed.has_value(), "unknown narrow_level");
   level = *parsed;
   return ds;
}

/// A struct holding std::arrays on the single-copy path, the per-element bool path and the nested path.
struct array_holder {
   array<uint8_t, 33>          key{};
   array<char, 65>             sig{};
   array<uint32_t, 2>          words{};
   array<bool, 3>              flags{};
   array<array<uint8_t, 2>, 2> nested{};

   SYSLIB_SERIALIZE( array_holder, (key)(sig)(words)(flags)(nested) )

   friend bool operator==(const array_holder& lhs, const array_holder& rhs) {
      return lhs.key == rhs.key && lhs.sig == rhs.sig && lhs.words == rhs.words && lhs.flags == rhs.flags &&
             lhs.nested == rhs.nested;
   }
};

// std::array overloads in `libraries/sysiolib/core/sysio/datastream.hpp`
SYSIO_TEST_BEGIN(datastream_std_array_test)
   using key_array    = array<uint8_t, 33>;
   using sig_array    = array<char, 65>;
   using word_array   = array<uint32_t, 3>;
   using color_array  = array<array_color, 3>;
   using level_array  = array<narrow_level, 2>;
   using bool_array   = array<bool, 4>;
   using nested_array = array<array<uint8_t, 2>, 3>;
   using empty_array  = array<uint8_t, 0>;

   key_array key{};
   for (size_t i = 0; i < key.size(); ++i)
      key[i] = static_cast<uint8_t>(0xf0 + i); // wraps past 0xff
   sig_array sig{};
   for (size_t i = 0; i < sig.size(); ++i)
      sig[i] = static_cast<char>(0x60 + i); // crosses 0x80
   const word_array   words{0x01020304, 0, 0xffffffff};
   const color_array  colors{array_color::red, array_color::green, array_color::blue};
   const bool_array   bools{true, false, true, true};
   const nested_array nested{{{1, 2}, {3, 4}, {5, 6}}};
   const empty_array  empty{};

   // ---------------------------------------------------------
   // Packs byte for byte as its elements packed one at a time
   CHECK_EQUAL( pack(key),    pack_each_element(key) )
   CHECK_EQUAL( pack(sig),    pack_each_element(sig) )
   CHECK_EQUAL( pack(words),  pack_each_element(words) )
   CHECK_EQUAL( pack(colors), pack_each_element(colors) )
   CHECK_EQUAL( pack(bools),  pack_each_element(bools) )
   CHECK_EQUAL( pack(nested), pack_each_element(nested) )

   const vector<char> expected_words{'\x04', '\x03', '\x02', '\x01', '\x00', '\x00', '\x00', '\x00',
                                     '\xff', '\xff', '\xff', '\xff'};
   CHECK_EQUAL( pack(words), expected_words )
   const vector<char> expected_nested{1, 2, 3, 4, 5, 6};
   CHECK_EQUAL( pack(nested), expected_nested )

   // ---------------------------------
   // No size prefix, unlike a C array
   CHECK_EQUAL( pack_size(key),    33 )
   CHECK_EQUAL( pack_size(sig),    65 )
   CHECK_EQUAL( pack_size(words),  12 )
   CHECK_EQUAL( pack_size(colors), 6 )
   CHECK_EQUAL( pack_size(bools),  4 )
   CHECK_EQUAL( pack_size(nested), 6 )
   CHECK_EQUAL( pack_size(empty),  0 )

   // -----------
   // Round trips
   CHECK_EQUAL( unpack<key_array>(pack(key)),       key )
   CHECK_EQUAL( unpack<sig_array>(pack(sig)),       sig )
   CHECK_EQUAL( unpack<word_array>(pack(words)),    words )
   CHECK_EQUAL( unpack<color_array>(pack(colors)),  colors )
   CHECK_EQUAL( unpack<bool_array>(pack(bools)),    bools )
   CHECK_EQUAL( unpack<nested_array>(pack(nested)), nested )

   // ------------------------------------------------------------
   // bool elements are read one at a time: any nonzero byte is true
   const vector<char> raw_bools{'\x00', '\x01', '\x02', '\xff'};
   const bool_array   read_bools = unpack<bool_array>(raw_bools);
   const bool_array   expected_bools{false, true, true, true};
   CHECK_EQUAL( read_bools, expected_bools )
   const vector<char> repacked_bools{'\x00', '\x01', '\x01', '\x01'};
   CHECK_EQUAL( pack(read_bools), repacked_bools )

   // ---------------------------------------------------
   // An enum's own overloads still run for each element
   const level_array  levels{narrow_level::low, narrow_level::high};
   const vector<char> expected_levels{'\x01', '\x02'};
   CHECK_EQUAL( pack(levels), expected_levels )
   CHECK_EQUAL( unpack<level_array>(pack(levels)), levels )
   const vector<char> unknown_level{'\x01', '\x03'};
   CHECK_ASSERT( "unknown narrow_level", [&](){ unpack<level_array>(unknown_level); } )

   // ---------------------------------------------------
   // A short read or write aborts with the same message
   const vector<char> short_key(key.size() - 1, '\x5a');
   CHECK_ASSERT( "datastream attempted to read past the end", [&](){ unpack<key_array>(short_key); } )
   const vector<char> short_words(words.size() * sizeof(uint32_t) - 1);
   CHECK_ASSERT( "datastream attempted to read past the end", [&](){ unpack<word_array>(short_words); } )
   const vector<char> short_bools(bools.size() - 1);
   CHECK_ASSERT( "datastream attempted to read past the end", [&](){ unpack<bool_array>(short_bools); } )

   // ...after one bounds check for the whole array, so it changes nothing
   vector<char> short_buffer(key.size() - 1, '\x5a');
   datastream<char*> short_out{short_buffer.data(), short_buffer.size()};
   CHECK_ASSERT( "datastream attempted to write past the end", [&](){ short_out << key; } )
   CHECK_EQUAL( short_buffer, vector<char>(key.size() - 1, '\x5a') )
   key_array untouched_key{};
   datastream<const char*> short_in{short_key.data(), short_key.size()};
   CHECK_ASSERT( "datastream attempted to read past the end", [&](){ short_in >> untouched_key; } )
   CHECK_EQUAL( untouched_key, key_array{} )

   // -------------------------------------------------------------------
   // A zero-length array writes and reads nothing, even on a null buffer
   CHECK_EQUAL( pack(empty).size(), 0 )
   CHECK_EQUAL( unpack<empty_array>(vector<char>{}), empty )

   // ------------------------
   // A struct holding arrays
   array_holder holder{};
   holder.key    = key;
   holder.sig    = sig;
   holder.words  = {0xdeadbeef, 0x00c0ffee};
   holder.flags  = {false, true, true};
   holder.nested = {{{7, 8}, {9, 10}}};

   vector<char> expected_holder;
   for (const vector<char>& part : {pack_each_element(holder.key), pack_each_element(holder.sig),
                                    pack_each_element(holder.words), pack_each_element(holder.flags),
                                    pack_each_element(holder.nested)})
      expected_holder.insert(expected_holder.end(), part.begin(), part.end());

   CHECK_EQUAL( pack_size(holder), 113 )
   CHECK_EQUAL( pack(holder), expected_holder )
   CHECK_EQUAL( unpack<array_holder>(pack(holder)), holder )
SYSIO_TEST_END

// Definitions in `sysio.cdt/libraries/sysio/datastream.hpp`
SYSIO_TEST_BEGIN(misc_datastream_test)
   // ---------------------------
   // vector<char> pack(const T&)
   static const string pack_str{"abcdefghi"};
   vector<char> pack_res{};
   pack_res = pack(pack_str);
   CHECK_EQUAL( memcmp(pack_str.data(), pack_res.data()+1, pack_str.size()), 0 )

   // --------------------------
   // size_t pack_size(const T&)
   int pack_size_i{42};
   double pack_size_d{3.14};
   string pack_size_s{"abcdefghi"};;
   CHECK_EQUAL( pack_size(pack_size_i),  4 )
   CHECK_EQUAL( pack_size(pack_size_d),  8 )
   CHECK_EQUAL( pack_size(pack_size_s), 10 )

   // -----------------------------
   // T unpack(const char*, size_t)
   static const char unpack_source_buffer[9]{'a','b','c','d','e','f','g','h','i'};
   char unpack_ch{};
   for (uint8_t i = 0; i < 9; ++i) {
      unpack_ch = unpack<char>(unpack_source_buffer+i, 9);
      CHECK_EQUAL( unpack_source_buffer[i], unpack_ch )
   }

   // -----------------------------
   // T unpack(const vector<char>&)
   static const vector<char> unpack_source_vec{'a','b','c','d','e','f','g','h','i'};
   for (uint8_t i = 0; i < 9; ++i) {
      unpack_ch = unpack<char>(unpack_source_buffer+i, 9);
      CHECK_EQUAL( unpack_source_buffer[i], unpack_ch )
   }
SYSIO_TEST_END

int main(int argc, char* argv[]) {
   bool verbose = false;
   if( argc >= 2 && std::strcmp( argv[1], "-v" ) == 0 ) {
      verbose = true;
   }
   silence_output(!verbose);

   SYSIO_TEST(datastream_test);
   SYSIO_TEST(datastream_specialization_test);
   SYSIO_TEST(datastream_stream_test);
   SYSIO_TEST(datastream_std_array_test);
   SYSIO_TEST(misc_datastream_test);
   return has_failed();
}
