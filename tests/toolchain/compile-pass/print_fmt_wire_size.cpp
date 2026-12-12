// The packed size of a print_fmt call is checked in 64 bits. std::size_t is 32 bits on wasm, where a larger total would
// otherwise be cut to a small one before the check.
#include <sysio/print.hpp>

#include <cstdint>
#include <limits>
#include <type_traits>

using sysio::print_detail::fits_wire_size;
using sysio::print_detail::to_wire_size;

constexpr uint64_t largest = std::numeric_limits<uint32_t>::max();
static_assert( sizeof(std::size_t) == sizeof(uint32_t) );
static_assert( fits_wire_size( 0 ) && fits_wire_size( largest ) );
static_assert( !fits_wire_size( largest + 1 ) && !fits_wire_size( std::numeric_limits<uint64_t>::max() ) );
static_assert( std::is_same_v<decltype( &to_wire_size ), uint32_t (*)( uint64_t )> );

extern "C" void apply( uint64_t a, uint64_t, uint64_t ) {
   to_wire_size( a );
}
