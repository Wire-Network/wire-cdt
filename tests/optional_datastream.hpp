#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

namespace optional_datastream {
   /// Expected value and stream position after decoding one optional.
   struct expected_read {
      std::optional<std::uint8_t> value;
      std::size_t end_position;
   };

   /// Each optional has a one-byte presence marker. Only present values have a payload byte.
   inline constexpr expected_read sequence[] = {{'a', 2}, {std::nullopt, 3}, {'b', 5}};
}
