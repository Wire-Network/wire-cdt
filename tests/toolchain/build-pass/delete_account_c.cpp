/// Compile the C delete_account API and keep its call, so the linked WASM imports `env.delete_account`.
#include <sysio/privileged.h>
#include <type_traits>

using c_delete_function = int64_t (*)(capi_name, capi_name);
static_assert(std::is_same_v<decltype(&::delete_account), c_delete_function>);

/// Dynamic arguments keep the call from being folded away.
extern "C" void apply(uint64_t account, uint64_t payer, uint64_t) {
   ::delete_account(account, payer);
}
