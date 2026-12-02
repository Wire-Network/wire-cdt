/// Compile the C++ retire_account API and keep its call, so the linked WASM imports `env.retire_account`.
#include <sysio/privileged.hpp>
#include <type_traits>

using retire_function = int64_t (*)(sysio::name, sysio::name);
static_assert(std::is_same_v<decltype(&sysio::retire_account), retire_function>);

/// Dynamic arguments keep the call from being folded away.
extern "C" void apply(uint64_t account, uint64_t payer, uint64_t) {
   sysio::retire_account(sysio::name{account}, sysio::name{payer});
}
