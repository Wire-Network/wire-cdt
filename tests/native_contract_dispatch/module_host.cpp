// Loads the module named on the command line as wire-sysio's native-module runtime does (dlopen with RTLD_NOW, then
// dlsym of apply), provides the intrinsics it calls, and checks which handler each apply() reaches.

#include <dlfcn.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

/// The chain's base-32 encoding of an account or action name of up to 12 characters.
constexpr uint64_t encode(std::string_view name) {
   uint64_t value = 0;
   for (std::size_t i = 0; i < 12; ++i) {
      uint64_t symbol = 0;
      if (i < name.size()) {
         const char c = name[i];
         symbol = c >= 'a' ? static_cast<uint64_t>(c - 'a') + 6 : c >= '1' ? static_cast<uint64_t>(c - '1') + 1 : 0;
      }
      value |= symbol << (64 - 5 * (i + 1));
   }
   return value;
}

constexpr uint64_t listener = encode("listener");
constexpr uint64_t alice    = encode("alice");
constexpr uint64_t bob      = encode("bob");
constexpr uint64_t carol    = encode("carol");

/// The action data: the `from` field every handler that takes an argument reads, and 127 more fields.
constexpr std::array<uint64_t, 128> fields = {carol, 7};
constexpr std::size_t one_field_size  = sizeof(uint64_t);
constexpr std::size_t two_fields_size = 2 * sizeof(uint64_t);

std::size_t           data_size = 0;        ///< bytes of `fields` the current action has
std::vector<uint64_t> reported;             ///< the names the handlers passed to `require_recipient`
bool                  fail_reports = false; ///< whether `require_recipient` fails the action
std::vector<char>     returned;             ///< the value the last action returned
unsigned              inline_count = 0;     ///< inline actions sent

/// What a failed contract assertion throws, through the module's frames.
struct assertion_failure : std::runtime_error {
   using std::runtime_error::runtime_error;
};

} // namespace

extern "C" {

uint32_t action_data_size() {
   return static_cast<uint32_t>(data_size);
}

uint32_t read_action_data(void* msg, uint32_t len) {
   std::memcpy(msg, fields.data(), len);
   return len;
}

void require_recipient(uint64_t name) {
   if (fail_reports)
      throw assertion_failure("require_recipient");
   reported.push_back(name);
}

void set_action_return_value(void* value, std::size_t size) {
   returned.assign(static_cast<const char*>(value), static_cast<const char*>(value) + size);
}

void send_inline(char*, std::size_t) {
   ++inline_count;
}

void sysio_assert(uint32_t test, const char* msg) {
   if (!test)
      throw assertion_failure(msg);
}

void sysio_assert_message(uint32_t test, const char* msg, uint32_t len) {
   if (!test)
      throw assertion_failure(std::string(msg, len));
}

void sysio_assert_code(uint32_t test, uint64_t) {
   if (!test)
      throw assertion_failure("assertion code");
}

} // extern "C"

namespace {

using apply_fn = void (*)(uint64_t receiver, uint64_t code, uint64_t action);

int failures = 0;

void expect(bool ok, std::string_view what) {
   if (!ok) {
      std::cerr << "FAILED: " << what << '\n';
      ++failures;
   }
}

/// Applies `code::action` with the first `size` bytes of `fields` and checks what the handlers reported.
void expect_reported(apply_fn apply, uint64_t code, std::string_view action, std::size_t size,
                     const std::vector<uint64_t>& expected, std::string_view what) {
   reported.clear();
   data_size = size;
   apply(listener, code, encode(action));
   expect(reported == expected, what);
}

/// Applies `code::action` with the first `size` bytes of `fields` and checks that it fails.
void expect_rejected(apply_fn apply, uint64_t code, std::string_view action, std::size_t size, std::string_view what) {
   data_size = size;
   try {
      apply(listener, code, encode(action));
      expect(false, what);
   } catch (const assertion_failure&) {
   }
}

} // namespace

int main(int argc, char** argv) {
   if (argc != 2) {
      std::cerr << "usage: " << argv[0] << " <module>\n";
      return 1;
   }
   // RTLD_NOW fails on any undefined symbol, including one only an unreachable function uses.
   void* module = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
   if (!module) {
      std::cerr << "FAILED: dlopen: " << dlerror() << '\n';
      return 1;
   }
   const auto apply = reinterpret_cast<apply_fn>(dlsym(module, "apply"));
   if (!apply) {
      std::cerr << "FAILED: dlsym: " << dlerror() << '\n';
      return 1;
   }

   expect_reported(apply, listener, "poke", one_field_size, {encode("poke"), carol}, "an action reaches its handler");
   expect(inline_count == 1, "an action sends another contract's action");
   expect_reported(apply, listener, "echo", one_field_size, {}, "a const action reaches its handler");
   expect(returned.size() == sizeof(carol) && std::memcmp(returned.data(), &carol, sizeof(carol)) == 0,
          "an action returns its handler's value");
   expect_rejected(apply, listener, "poke", two_fields_size, "an action rejects data left after its arguments");
   expect_rejected(apply, listener, "transfer", one_field_size,
                   "a notification handler is not an action of the contract");

   expect_reported(apply, alice, "transfer", two_fields_size, {encode("onalice"), carol},
                   "a named contract's notification reaches its own handler, not the any-contract one");
   expect_reported(apply, bob, "transfer", two_fields_size, {encode("onany"), carol},
                   "another contract's notification reaches the any-contract handler");
   expect_reported(apply, alice, "settle", two_fields_size, {encode("onsettle")},
                   "a handler without arguments receives its notification");
   expect_reported(apply, bob, "settle", two_fields_size, {}, "no handler takes settle from another contract");
   expect_reported(apply, alice, "poke", one_field_size, {}, "another contract's poke is not the contract's action");
   expect_reported(apply, alice, "unknown", one_field_size, {}, "a notification without a handler does nothing");

   // A failure frees the action data. Repeated, because LeakSanitizer overlooks a block that a stale pointer on the
   // stack still reaches.
   fail_reports = true;
   for (int i = 0; i < 10; ++i) {
      expect_rejected(apply, alice, "settle", sizeof(fields), "a notification fails with its handler");
      expect_rejected(apply, listener, "poke", sizeof(fields), "an action fails while its arguments are unpacked");
   }

   return failures == 0 ? 0 : 1;
}
