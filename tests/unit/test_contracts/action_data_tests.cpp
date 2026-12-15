/**
 * Actions covering each shape the generated dispatcher treats differently, for
 * tests/integration/action_data_tests.cpp.
 */
#include <sysio/sysio.hpp>
#include <sysio/binary_extension.hpp>

#include <cstring>
#include <optional>
#include <vector>

#include "../../optional_datastream.hpp"

using namespace sysio;

/// An alias of an `ignore` parameter type; the dispatcher treats it as `ignore` too.
using ignored_bytes = ignore<std::vector<char>>;

class [[sysio::contract]] action_data_tests : public contract {
public:
   using contract::contract;

   [[sysio::action]] void args(name nm, uint64_t value) {
      check(nm == "alice"_n && value == 42, "unexpected arguments");
   }

   [[sysio::action]] void noargs() {}

   [[sysio::action]] void ext(name nm, binary_extension<name> extra) {
      check(!extra || extra.value() == "bob"_n, "unexpected extension");
   }

   /// Reads its `ignore` parameter itself, then checks the data was read to the end.
   [[sysio::action]] void ignored(name nm, ignore<std::vector<char>> rest) {
      auto& ds = get_datastream();
      std::vector<char> bytes;
      ds >> bytes;
      check_action_data_consumed(ds);
   }

   /// Declares an `ignore` parameter and never reads it.
   [[sysio::action]] void ignoredraw(name nm, ignore<std::vector<char>> rest) {}

   /// The same, taking the `ignore` parameter by const reference.
   [[sysio::action]] void ignoredref(const name& nm, const ignore<std::vector<char>>& rest) {}

   /// The same, naming the `ignore` parameter's type through an alias.
   [[sysio::action]] void ignoredalias(name nm, ignored_bytes rest) {}

   /// Reads three optional bytes from action data into the same destination.
   [[sysio::action]] void readoptional(ignore<std::optional<uint8_t>> first, ignore<std::optional<uint8_t>> second,
                                       ignore<std::optional<uint8_t>> third) {
      auto& ds = get_datastream();
      std::optional<uint8_t> value;
      constexpr auto unexpected_value = "incorrect decoded optional";
      constexpr auto unexpected_position = "incorrect position after optional";
      for (const auto& expected : optional_datastream::sequence) {
         ds >> value;
         check(value == expected.value, unexpected_value);
         check(ds.tellp() == expected.end_position, unexpected_position);
      }
      check_action_data_consumed(ds);
   }

   [[sysio::action]] uint64_t retval(uint64_t value) { return value + 1; }

   /// Reads its own action data into a buffer shorter than it: the call returns the bytes copied, as on Antelope, and
   /// fills the buffer with the first bytes, writing nothing past it.
   [[sysio::action]] void shortread(name nm, uint64_t value) {
      constexpr uint32_t full_size  = sizeof(name) + sizeof(uint64_t);
      constexpr uint32_t short_size = 5;
      constexpr char     untouched  = 0x5a;
      char full[full_size];
      check(sysio::read_action_data(full, full_size) == full_size, "a full read returns the size");
      check(sysio::read_action_data(nullptr, 0) == full_size, "a size query returns the size");
      char part[full_size];
      std::memset(part, untouched, sizeof(part));
      check(sysio::read_action_data(part, short_size) == short_size, "a short read returns the bytes copied");
      check(std::memcmp(part, full, short_size) == 0, "a short read copies the first bytes");
      for (uint32_t i = short_size; i < full_size; ++i)
         check(part[i] == untouched, "a short read writes nothing past the buffer");
   }

   /// Notifies `to`, whose handler reads only the first argument.
   [[sysio::action]] void notify(name to, name nm, uint64_t value) { require_recipient(to); }

   [[sysio::on_notify("*::notify")]] void on_notify(name to) {
      check(to == get_self(), "notified the wrong account");
   }
};
