#pragma once

#include <bluegrass/meta/preprocessor.hpp>
#include <array>
#include <cstddef>
#include <type_traits>
#define SYSLIB_REFLECT_MEMBER_OP( OP, elem ) \
  OP t.elem

#define SYSLIB_REFLECT_MEMBER_COUNT( OP, elem ) \
  OP 1

#define SYSLIB_REFLECT_SEQ_NIL(x) (x)

namespace sysio {
   /// Whether `Stream` is the console stream `sysio::iostream`, which the serialization `operator<<` overloads leave to
   /// the console's own `operator<<`: on it, `<<` prints the value.
   template <typename Stream>
   inline constexpr bool is_console_stream_v = false;
}

namespace sysio::serialization_detail {

template<typename T>
constexpr bool abi_image_members(const T*) { return false; }

// The macros opt in only when every byte is covered in datastream order.
// Unannotated and custom serializers use the datastream path.
template<typename T>
struct abi_image {
   static constexpr bool value = std::is_same_v<T, std::remove_cv_t<T>> &&
      (std::is_integral_v<T> || std::is_same_v<T, float> || std::is_same_v<T, double>) && !std::is_same_v<T, bool>
      ? true : abi_image_members(static_cast<const T*>(nullptr));
};

template<typename T, std::size_t N>
struct abi_image<std::array<T, N>> {
   static constexpr bool value = N != 0 && sizeof(std::array<T, N>) == N * sizeof(T) && abi_image<T>::value;
};

template<typename T>
constexpr bool image_member(std::size_t offset, std::size_t& next) {
   const bool contiguous = offset == next;
   next += sizeof(T);
   return contiguous && abi_image<T>::value;
}

} // namespace sysio::serialization_detail

#define SYSLIB_ABI_IMAGE_ADDRESSABLE( OP, elem ) \
  OP requires { typename std::enable_if_t<std::is_member_object_pointer_v<decltype(&Row::elem)>>; }

#define SYSLIB_ABI_IMAGE_MEMBER( OP, elem ) \
  OP ::sysio::serialization_detail::image_member<decltype(Row::elem)>(offsetof(Row, elem), next)

/**
 *  @defgroup serialize Serialize
 *  @ingroup core
 *  @brief Defines C++ API to serialize and deserialize object
 */

/**
 *  Defines serialization and deserialization for a class
 *
 *  @ingroup serialize
 *  @param TYPE - the class to have its serialization and deserialization defined
 *  @param MEMBERS - a sequence of member names.  (field1)(field2)(field3)
 */
#define SYSLIB_SERIALIZE( TYPE,  MEMBERS ) \
 friend constexpr bool abi_image_members(const TYPE*) { \
    return []<typename Row>() constexpr { \
       if constexpr (std::is_standard_layout_v<Row> && std::is_trivially_copyable_v<Row> \
                     BLUEGRASS_META_FOREACH_SEQ(SYSLIB_ABI_IMAGE_ADDRESSABLE, &&, MEMBERS)) { \
          std::size_t next = 0; \
          return (true BLUEGRASS_META_FOREACH_SEQ(SYSLIB_ABI_IMAGE_MEMBER, &&, MEMBERS)) && next == sizeof(Row); \
       } else { \
          return false; \
       } \
    }.template operator()<TYPE>(); \
 } \
 template<typename DataStream> requires ( !::sysio::is_console_stream_v<DataStream> ) \
 friend constexpr DataStream& operator << ( DataStream& ds, const TYPE& t ){ \
    uint32_t member_count = 0 BLUEGRASS_META_FOREACH_SEQ( SYSLIB_REFLECT_MEMBER_COUNT, +, MEMBERS ) ; \
    return member_count == 0 ? ds : (ds BLUEGRASS_META_FOREACH_SEQ( SYSLIB_REFLECT_MEMBER_OP, <<, MEMBERS ));\
 }\
 template<typename DataStream> \
 friend constexpr DataStream& operator >> ( DataStream& ds, TYPE& t ){ \
    uint32_t member_count = 0 BLUEGRASS_META_FOREACH_SEQ( SYSLIB_REFLECT_MEMBER_COUNT, +, MEMBERS ) ; \
    return member_count == 0 ? ds : (ds BLUEGRASS_META_FOREACH_SEQ( SYSLIB_REFLECT_MEMBER_OP, >>, MEMBERS ));\
 }

/**
 *  Defines serialization and deserialization for a class which inherits from other classes that
 *  have their serialization and deserialization defined
 *
 *  @ingroup serialize
 *  @param TYPE - the class to have its serialization and deserialization defined
 *  @param BASE - a sequence of base class names (basea)(baseb)(basec)
 *  @param MEMBERS - a sequence of member names.  (field1)(field2)(field3)
 */
#define SYSLIB_SERIALIZE_DERIVED( TYPE, BASE, MEMBERS ) \
 template<typename DataStream> requires ( !::sysio::is_console_stream_v<DataStream> ) \
 friend constexpr DataStream& operator << ( DataStream& ds, const TYPE& t ){ \
    ds << static_cast<const BASE&>(t); \
    uint32_t member_count = 0 BLUEGRASS_META_FOREACH_SEQ( SYSLIB_REFLECT_MEMBER_COUNT, +, MEMBERS ); \
    return member_count == 0 ? ds : (ds BLUEGRASS_META_FOREACH_SEQ( SYSLIB_REFLECT_MEMBER_OP, <<, MEMBERS ));\
 }\
 template<typename DataStream> \
 friend constexpr DataStream& operator >> ( DataStream& ds, TYPE& t ){ \
    ds >> static_cast<BASE&>(t); \
    uint32_t member_count = 0 BLUEGRASS_META_FOREACH_SEQ( SYSLIB_REFLECT_MEMBER_COUNT, +, MEMBERS ); \
    return member_count == 0 ? ds : (ds BLUEGRASS_META_FOREACH_SEQ( SYSLIB_REFLECT_MEMBER_OP, >>, MEMBERS ));\
 }

#define SYSLIB_SERIALIZE_DERIVED_EMPTY( TYPE, BASE ) \
 friend constexpr bool abi_image_members(const TYPE*) { \
    return std::is_standard_layout_v<TYPE> && std::is_trivially_copyable_v<TYPE> \
       && sizeof(TYPE) == sizeof(BASE) && ::sysio::serialization_detail::abi_image<BASE>::value; \
 } \
 template<typename DataStream> requires ( !::sysio::is_console_stream_v<DataStream> ) \
 friend constexpr DataStream& operator << ( DataStream& ds, const TYPE& t ){ \
    ds << static_cast<const BASE&>(t); \
    return ds;\
 }\
 template<typename DataStream> \
 friend constexpr DataStream& operator >> ( DataStream& ds, TYPE& t ){ \
    ds >> static_cast<BASE&>(t); \
    return ds;\
 }
