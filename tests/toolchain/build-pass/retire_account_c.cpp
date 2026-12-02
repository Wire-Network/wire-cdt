/// Compile the C retire_account API and keep its call, so the linked WASM imports `env.retire_account`.
#include <sysio/privileged.h>
#include <type_traits>

using c_retire_function = int64_t (*)(capi_name, capi_name);
static_assert(std::is_same_v<decltype(&::retire_account), c_retire_function>);

/// Dynamic arguments keep the call from being folded away.
extern "C" void apply(uint64_t account, uint64_t payer, uint64_t) {
   ::retire_account(account, payer);
}
