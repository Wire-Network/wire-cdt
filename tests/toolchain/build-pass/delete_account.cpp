/// Compile the C++ delete_account API and keep its call, so the linked WASM imports `env.delete_account`.
#include <sysio/privileged.hpp>
#include <type_traits>

using delete_function = int64_t (*)(sysio::name, sysio::name);
static_assert(std::is_same_v<decltype(&sysio::delete_account), delete_function>);

/// Dynamic arguments keep the call from being folded away.
extern "C" void apply(uint64_t account, uint64_t payer, uint64_t) {
   sysio::delete_account(sysio::name{account}, sysio::name{payer});
}
