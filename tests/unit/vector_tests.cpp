/**
 *  @file
 *  @copyright defined in sysio.cdt/LICENSE.txt
 */

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

#include <sysio/tester.hpp>

/// Fills every new block with a byte that is not 0: the native heap starts as zeros, so a vector that grew into new
/// memory without filling it would still read zeros.
void* operator new( std::size_t size ) {
   constexpr int fresh_byte = 0xa5;
   void*         block      = std::malloc( size );
   if ( block != nullptr )
      std::memset( block, fresh_byte, size );
   return block;
}

void operator delete( void* block ) noexcept { std::free( block ); }

void operator delete( void* block, std::size_t ) noexcept { std::free( block ); }

namespace {
   /// An enum is not an arithmetic type, so a vector constructs its elements one at a time.
   enum class color : uint8_t { none, red };

   /// Checks that the vectors libc++ grows without a value hold zeros: vector(n), and resize(n) with and without spare
   /// capacity. The sizes cover an empty vector, a few elements, and more than one reallocation. `dirty` fills the
   /// memory first, so a missing fill shows.
   template <typename T>
   void check_zero_fill( const T zero, const T dirty ) {
      constexpr std::size_t capacity = 1200;
      for ( const std::size_t from : { 0, 1, 5, 64 } ) {
         for ( const std::size_t to : { 0, 1, 7, 8, 65, 1000 } ) {
            for ( const bool spare : { false, true } ) {
               std::vector<T> grown;
               if ( spare )
                  grown.assign( capacity, dirty );
               grown.assign( from, dirty );
               grown.resize( to );
               CHECK_EQUAL( grown.size(), to )
               bool matches = true;
               for ( std::size_t i = 0; i < grown.size(); ++i )
                  matches = matches && grown[i] == ( i < from ? dirty : zero );
               CHECK_EQUAL( matches, true )
            }
            const std::vector<T> sized( to );
            CHECK_EQUAL( sized.size(), to )
            bool matches = true;
            for ( const T& element : sized )
               matches = matches && element == zero;
            CHECK_EQUAL( matches, true )
         }
      }
   }

   /// Checks the fills on both sides of the count from which libc++ uses memset: vector(n), and resize(n) that adds
   /// one fewer, as many, and one more elements than that count, with and without spare capacity.
   template <typename T>
   void check_zero_fill_threshold( const T zero, const T dirty ) {
      constexpr std::size_t memset_min = std::__zero_fill_memset_min_count;
      constexpr std::size_t capacity   = 64;
      static_assert( memset_min >= 1 && memset_min + 4 <= capacity );
      for ( const std::size_t from : { 0, 3 } ) {
         for ( const std::size_t added : { memset_min - 1, memset_min, memset_min + 1 } ) {
            for ( const bool spare : { false, true } ) {
               std::vector<T> grown;
               if ( spare )
                  grown.assign( capacity, dirty );
               grown.assign( from, dirty );
               grown.resize( from + added );
               CHECK_EQUAL( grown.size(), from + added )
               bool matches = true;
               for ( std::size_t i = 0; i < grown.size(); ++i )
                  matches = matches && grown[i] == ( i < from ? dirty : zero );
               CHECK_EQUAL( matches, true )
            }
            const std::vector<T> sized( added );
            CHECK_EQUAL( sized.size(), added )
            bool matches = true;
            for ( const T& element : sized )
               matches = matches && element == zero;
            CHECK_EQUAL( matches, true )
         }
      }
   }
}

// Definitions in `libraries/libc++/cdt-libcxx/include/vector` and `__split_buffer`
SYSIO_TEST_BEGIN(zero_fill_test)
   check_zero_fill<char>( 0, 'x' );
   check_zero_fill<unsigned char>( 0, 0xff );
   check_zero_fill<uint16_t>( 0, 0xffff );
   check_zero_fill<int32_t>( 0, -1 );
   check_zero_fill<uint64_t>( 0, ~uint64_t{ 0 } );
   check_zero_fill<float>( 0.0f, -2.0f );
   check_zero_fill<double>( 0.0, 1.5 );
   check_zero_fill<color>( color::none, color::red );
SYSIO_TEST_END

SYSIO_TEST_BEGIN(zero_fill_threshold_test)
   check_zero_fill_threshold<char>( 0, 'x' );
   check_zero_fill_threshold<unsigned char>( 0, 0xff );
   check_zero_fill_threshold<uint16_t>( 0, 0xffff );
   check_zero_fill_threshold<int32_t>( 0, -1 );
   check_zero_fill_threshold<uint64_t>( 0, ~uint64_t{ 0 } );
   check_zero_fill_threshold<float>( 0.0f, -2.0f );
   check_zero_fill_threshold<double>( 0.0, 1.5 );
SYSIO_TEST_END

SYSIO_TEST_BEGIN(default_member_value_test)
   struct with_default { int value = 7; };
   std::vector<with_default> elements( 3 );
   elements.resize( 50 );
   bool matches = true;
   for ( const with_default& element : elements )
      matches = matches && element.value == 7;
   CHECK_EQUAL( matches, true )
SYSIO_TEST_END

// This libc++ supports const elements, which a vector constructs one at a time whatever their type.
SYSIO_TEST_BEGIN(const_element_test)
   struct with_destructor { int value; ~with_destructor() {} };
   const std::vector<const int> numbers( 4 );
   std::vector<const with_destructor> elements( 2 );
   elements.resize( 8 );
   CHECK_EQUAL( numbers.size(), 4 )
   CHECK_EQUAL( elements.size(), 8 )
   bool matches = true;
   for ( const int number : numbers )
      matches = matches && number == 0;
   for ( const with_destructor& element : elements )
      matches = matches && element.value == 0;
   CHECK_EQUAL( matches, true )
SYSIO_TEST_END

SYSIO_TEST_BEGIN(bool_test)
   std::vector<bool> bits( 3, true );
   bits.resize( 70 );
   bool matches = bits.size() == 70;
   for ( std::size_t i = 0; i < bits.size(); ++i )
      matches = matches && bits[i] == ( i < 3 );
   CHECK_EQUAL( matches, true )
SYSIO_TEST_END

int main(int argc, char* argv[]) {
   bool verbose = false;
   if( argc >= 2 && std::strcmp( argv[1], "-v" ) == 0 ) {
      verbose = true;
   }
   silence_output(!verbose);

   SYSIO_TEST(zero_fill_test)
   SYSIO_TEST(zero_fill_threshold_test)
   SYSIO_TEST(default_member_value_test)
   SYSIO_TEST(const_element_test)
   SYSIO_TEST(bool_test)
   return has_failed();
}
