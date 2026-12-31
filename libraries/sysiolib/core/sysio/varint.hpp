/**
 *  @file
 *  @copyright defined in eos/LICENSE
 */
#pragma once

#include <cstdint>
#include "check.hpp"

namespace sysio {
   /**
    * @defgroup varint Variable Length Integer Type
    * @ingroup core
    * @ingroup types
    * @brief Defines variable length integer type which provides more efficient serialization
    */

   /// @cond IMPLEMENTATIONS
   namespace detail::varint {
      /// Bits of each encoded byte that carry the value.
      inline constexpr uint8_t payload_mask = 0x7f;
      /// Set on every encoded byte that is followed by another byte of the same value.
      inline constexpr uint8_t continuation_bit = 0x80;
      /// Value bits carried by each encoded byte.
      inline constexpr uint8_t bits_per_byte = 7;
      /// Width of the encoded storage shared by signed_int and unsigned_int.
      inline constexpr uint8_t value_bits = 32;

      /// Encoded size of a 32-bit `unsigned_int` value, in bytes. Usable in constant expressions, unlike
      /// `pack_size`.
      constexpr uint32_t unsigned_int_size( uint32_t value ) {
         uint32_t size = 1;
         while ( value > payload_mask ) {
            value >>= bits_per_byte;
            ++size;
         }
         return size;
      }
   } // namespace detail::varint
   /// @endcond

   /**
    *  Variable Length Unsigned Integer. This provides more efficient serialization of 32-bit unsigned int.
    *  It serialuzes a 32-bit unsigned integer in as few bytes as possible
    *  `varuint32` is unsigned and uses [VLQ or Base-128 encoding](https://en.wikipedia.org/wiki/Variable-length_quantity)
    *
    *  @ingroup varint
    */
   struct unsigned_int {
       /**
        * Construct a new unsigned int object
        *
        * @param v - Source
        */
       constexpr unsigned_int( uint32_t v = 0 ):value(v){}

       /**
        * Construct a new unsigned int object from a type that is convertible to uint32_t
        *
        * @tparam T - Type of the source
        * @param v - Source
        * @pre T must be convertible to uint32_t
        */
       template<typename T>
       constexpr unsigned_int( T v ):value(v){}

       //operator uint32_t()const { return value; }
       //operator uint64_t()const { return value; }

       /**
        * Convert unsigned_int as T
        *
        * @tparam T - Target type of conversion
        * @return T - Converted target
        */
       template<typename T>
       constexpr operator T()const { return static_cast<T>(value); }

       /// @cond OPERATORS

       /**
        * Assign 32-bit unsigned integer
        *
        * @param v - Soruce
        * @return unsigned_int& - Reference to this object
        */
       constexpr unsigned_int& operator=( uint32_t v ) { value = v; return *this; }

       /// @endcond

       /**
        * Contained value
        */
       uint32_t value;

       /// @cond OPERATORS

       /**
        * Check equality between a unsigned_int object and 32-bit unsigned integer
        *
        * @param i - unsigned_int object to compare
        * @param v - 32-bit unsigned integer to compare
        * @return true - if equal
        * @return false - otherwise
        */
       constexpr friend bool operator==( const unsigned_int& i, const uint32_t& v ) { return i.value == v; }

       /**
        * Check equality between 32-bit unsigned integer and  a unsigned_int object
        *
        * @param i - 32-bit unsigned integer to compare
        * @param v - unsigned_int object to compare
        * @return true - if equal
        * @return false - otherwise
        */
       constexpr friend bool operator==( const uint32_t& i, const unsigned_int& v ) { return i == v.value; }

       /**
        * Check equality between two unsigned_int objects
        *
        * @param i - First unsigned_int object to compare
        * @param v - Second unsigned_int object to compare
        * @return true - if equal
        * @return false - otherwise
        */
       constexpr friend bool operator==( const unsigned_int& i, const unsigned_int& v ) { return i.value == v.value; }

       /**
        * Check inequality between a unsigned_int object and 32-bit unsigned integer
        *
        * @param i - unsigned_int object to compare
        * @param v - 32-bit unsigned integer to compare
        * @return true - if inequal
        * @return false - otherwise
        */
       constexpr friend bool operator!=( const unsigned_int& i, const uint32_t& v ) { return i.value != v; }

       /**
        * Check inequality between 32-bit unsigned integer and  a unsigned_int object
        *
        * @param i - 32-bit unsigned integer to compare
        * @param v - unsigned_int object to compare
        * @return true - if unequal
        * @return false - otherwise
        */
       constexpr friend bool operator!=( const uint32_t& i, const unsigned_int& v ) { return i != v.value; }

       /**
        * Check inequality between two unsigned_int objects
        *
        * @param i - First unsigned_int object to compare
        * @param v - Second unsigned_int object to compare
        * @return true - if inequal
        * @return false - otherwise
        */
       constexpr friend bool operator!=( const unsigned_int& i, const unsigned_int& v ) { return i.value != v.value; }

       /**
        * Check if the given unsigned_int object is less than the given 32-bit unsigned integer
        *
        * @param i - unsigned_int object to compare
        * @param v - 32-bit unsigned integer to compare
        * @return true - if i less than v
        * @return false - otherwise
        */
       constexpr friend bool operator<( const unsigned_int& i, const uint32_t& v ) { return i.value < v; }

       /**
        * Check if the given 32-bit unsigned integer is less than the given unsigned_int object
        *
        * @param i - 32-bit unsigned integer to compare
        * @param v - unsigned_int object to compare
        * @return true -  if i less than v
        * @return false - otherwise
        */
       constexpr friend bool operator<( const uint32_t& i, const unsigned_int& v ) { return i < v.value; }

       /**
        * Check if the first given unsigned_int is less than the second given unsigned_int object
        *
        * @param i - First unsigned_int object to compare
        * @param v - Second unsigned_int object to compare
        * @return true -  if i less than v
        * @return false - otherwise
        */
       constexpr friend bool operator<( const unsigned_int& i, const unsigned_int& v ) { return i.value < v.value; }

       /**
        * Check if the given unsigned_int object is greater or equal to the given 32-bit unsigned integer
        *
        * @param i - unsigned_int object to compare
        * @param v - 32-bit unsigned integer to compare
        * @return true - if i is greater or equal to v
        * @return false - otherwise
        */
       constexpr friend bool operator>=( const unsigned_int& i, const uint32_t& v ) { return i.value >= v; }

       /**
        * Check if the given 32-bit unsigned integer is greater or equal to the given unsigned_int object
        *
        * @param i - 32-bit unsigned integer to compare
        * @param v - unsigned_int object to compare
        * @return true -  if i is greater or equal to v
        * @return false - otherwise
        */
       constexpr friend bool operator>=( const uint32_t& i, const unsigned_int& v ) { return i >= v.value; }

       /**
        * Check if the first given unsigned_int is greater or equal to the second given unsigned_int object
        *
        * @param i - First unsigned_int object to compare
        * @param v - Second unsigned_int object to compare
        * @return true -  if i is greater or equal to v
        * @return false - otherwise
        */
       constexpr friend bool operator>=( const unsigned_int& i, const unsigned_int& v ) { return i.value >= v.value; }


       /// @endcond

       /// @cond IMPLEMENTATIONS

       /**
        *  Serialize an unsigned_int object with as few bytes as possible
        *
        *  @param ds - The stream to write
        *  @param v - The value to serialize
        *  @tparam DataStream - Type of datastream
        *  @return DataStream& - Reference to the datastream
        */
       template<typename DataStream>
       friend DataStream& operator << ( DataStream& ds, const unsigned_int& v ){
          uint64_t val = v.value;
          do {
             uint8_t b = uint8_t(val) & 0x7f;
             val >>= 7;
             b |= ((val > 0) << 7);
             ds.write((char*)&b,1);//.put(b);
          } while( val );
          return ds;
       }

       /**
        *  Deserialize an unsigned_int object
        *
        *  Like the node, reads at most five bytes and fails if the fifth byte has its
        *  continuation bit set. Payload bits beyond the 32nd are discarded.
        *
        *  @param ds - The stream to read
        *  @param vi - The destination for deserialized value
        *  @tparam DataStream - Type of datastream
        *  @return DataStream& - Reference to the datastream
        *  @pre `ds` holds the encoded bytes; reading past its end fails the stream's own bounds check
        */
       template<typename DataStream>
       friend DataStream& operator >> ( DataStream& ds, unsigned_int& vi ){
         uint32_t v = 0; char b = 0; uint8_t by = 0;
         do {
            ds.get(b);
            v |= uint32_t(uint8_t(b) & detail::varint::payload_mask) << by;
            by += detail::varint::bits_per_byte;
         } while( (uint8_t(b) & detail::varint::continuation_bit) && by < detail::varint::value_bits );
         sysio::check(!(uint8_t(b) & detail::varint::continuation_bit), "unsigned_int is longer than five bytes");
         vi.value = v;
         return ds;
       }

       /// @endcond
   };

   /**
    *  Variable Length Signed Integer. This provides more efficient serialization of 32-bit signed int.
    *  It serializes a 32-bit signed integer in as few bytes as possible.
    *
    *  @ingroup varint
    *  @note `varint32' is signed and uses [Zig-Zag encoding](https://developers.google.com/protocol-buffers/docs/encoding#signed-integers)
    */
   struct signed_int {
       /**
        * Construct a new signed int object
        *
        * @param v - Source
        */
       constexpr signed_int( int32_t v = 0 ):value(v){}

       /// @cond OPERATORS

       /**
        * Convert signed_int to primitive 32-bit signed integer
        *
        * @return int32_t - The converted result
        */
       constexpr operator int32_t()const { return value; }


       /**
        * Assign an object that is convertible to int32_t
        *
        * @tparam T - Type of the assignment object
        * @param v - Source
        * @return unsigned_int& - Reference to this object
        */
       template<typename T>
       constexpr signed_int& operator=( const T& v ) { value = v; return *this; }

       /**
        * Increment operator
        *
        * @return signed_int - New signed_int with value incremented from the current object's value
        */
       constexpr signed_int operator++(int) { return value++; }

       /**
        * Increment operator
        *
        * @return signed_int - Reference to current object
        */
       constexpr signed_int& operator++(){ ++value; return *this; }

       /// @endcond

       /**
        * Contained value
        */
       int32_t value;

       /// @cond OPERATORS

       /**
        * Check equality between a signed_int object and 32-bit integer
        *
        * @param i - signed_int object to compare
        * @param v - 32-bit integer to compare
        * @return true - if equal
        * @return false - otherwise
        */
       constexpr friend bool operator==( const signed_int& i, const int32_t& v ) { return i.value == v; }

       /**
        * Check equality between 32-bit integer and  a signed_int object
        *
        * @param i - 32-bit integer to compare
        * @param v - signed_int object to compare
        * @return true - if equal
        * @return false - otherwise
        */
       constexpr friend bool operator==( const int32_t& i, const signed_int& v ) { return i == v.value; }

       /**
        * Check equality between two signed_int objects
        *
        * @param i - First signed_int object to compare
        * @param v - Second signed_int object to compare
        * @return true - if equal
        * @return false - otherwise
        */
       constexpr friend bool operator==( const signed_int& i, const signed_int& v ) { return i.value == v.value; }


       /**
        * Check inequality between a signed_int object and 32-bit integer
        *
        * @param i - signed_int object to compare
        * @param v - 32-bit integer to compare
        * @return true - if inequal
        * @return false - otherwise
        */
       constexpr friend bool operator!=( const signed_int& i, const int32_t& v )    { return i.value != v; }

       /**
        * Check inequality between 32-bit integer and  a signed_int object
        *
        * @param i - 32-bit integer to compare
        * @param v - signed_int object to compare
        * @return true - if unequal
        * @return false - otherwise
        */
       constexpr friend bool operator!=( const int32_t& i, const signed_int& v ) { return i != v.value; }

       /**
        * Check inequality between two signed_int objects
        *
        * @param i - First signed_int object to compare
        * @param v - Second signed_int object to compare
        * @return true - if inequal
        * @return false - otherwise
        */
       constexpr friend bool operator!=( const signed_int& i, const signed_int& v ) { return i.value != v.value; }

       /**
        * Check if the given signed_int object is less than the given 32-bit integer
        *
        * @param i - signed_int object to compare
        * @param v - 32-bit integer to compare
        * @return true - if i less than v
        * @return false - otherwise
        */
       constexpr friend bool operator<( const signed_int& i, const int32_t& v ) { return i.value < v; }

       /**
        * Check if the given 32-bit integer is less than the given signed_int object
        *
        * @param i - 32-bit integer to compare
        * @param v - signed_int object to compare
        * @return true -  if i less than v
        * @return false - otherwise
        */
       constexpr friend bool operator<( const int32_t& i, const signed_int& v ) { return i < v.value; }

       /**
        * Check if the first given signed_int is less than the second given signed_int object
        *
        * @param i - First signed_int object to compare
        * @param v - Second signed_int object to compare
        * @return true -  if i less than v
        * @return false - otherwise
        */
       constexpr friend bool operator<( const signed_int& i, const signed_int& v ) { return i.value < v.value; }


       /**
        * Check if the given signed_int object is greater or equal to the given 32-bit integer
        *
        * @param i - signed_int object to compare
        * @param v - 32-bit integer to compare
        * @return true - if i is greater or equal to v
        * @return false - otherwise
        */
       constexpr friend bool operator>=( const signed_int& i, const int32_t& v ) { return i.value >= v; }

       /**
        * Check if the given 32-bit integer is greater or equal to the given signed_int object
        *
        * @param i - 32-bit integer to compare
        * @param v - signed_int object to compare
        * @return true -  if i is greater or equal to v
        * @return false - otherwise
        */
       constexpr friend bool operator>=( const int32_t& i, const signed_int& v ) { return i >= v.value; }

       /**
        * Check if the first given signed_int is greater or equal to the second given signed_int object
        *
        * @param i - First signed_int object to compare
        * @param v - Second signed_int object to compare
        * @return true -  if i is greater or equal to v
        * @return false - otherwise
        */
       constexpr friend bool operator>=( const signed_int& i, const signed_int& v ) { return i.value >= v.value; }

       /// @endcond

       /// @cond IMPLEMENTATIONS

       /**
        *  Serialize an signed_int object with as few bytes as possible
        *
        *  @param ds - The stream to write
        *  @param v - The value to serialize
        *  @tparam DataStream - Type of datastream
        *  @return DataStream& - Reference to the datastream
        */
       template<typename DataStream>
       friend DataStream& operator << ( DataStream& ds, const signed_int& v ){
         uint32_t val = uint32_t((v.value<<1) ^ (v.value>>31));
         do {
            uint8_t b = uint8_t(val) & 0x7f;
            val >>= 7;
            b |= ((val > 0) << 7);
            ds.write((char*)&b,1);//.put(b);
         } while( val );
          return ds;
       }

       /**
        *  Deserialize a signed_int object
        *
        *  Like the node, reads at most five bytes and fails if the fifth byte has its
        *  continuation bit set. Payload bits beyond the 32nd are discarded before Zig-Zag decoding.
        *
        *  @param ds - The stream to read
        *  @param vi - The destination for deserialized value
        *  @tparam DataStream - Type of datastream
        *  @return DataStream& - Reference to the datastream
        */
       template<typename DataStream>
       friend DataStream& operator >> ( DataStream& ds, signed_int& vi ){
         uint32_t v = 0; char b = 0; uint8_t by = 0;
         do {
            ds.get(b);
            v |= uint32_t(uint8_t(b) & detail::varint::payload_mask) << by;
            by += detail::varint::bits_per_byte;
         } while( (uint8_t(b) & detail::varint::continuation_bit) && by < detail::varint::value_bits );
         sysio::check(!(uint8_t(b) & detail::varint::continuation_bit), "signed_int is longer than five bytes");
         vi.value = (v>>1) ^ (~(v&1)+1ull);
         return ds;
       }

       /// @endcond
   };
}
