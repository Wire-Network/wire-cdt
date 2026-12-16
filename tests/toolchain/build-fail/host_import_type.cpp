// Verifies that cdt-ld fails a link whose module imports a chain host function with a type other than the chain's,
// naming the import, the declared type and the chain's type. wasm-ld checks no import types, and cdt.imports lists
// each host function with its wasm type. build-pass/host_import_type links the same calls declared with the chain's
// types. Each case selects one declaration.

#include <stdint.h>

extern "C" {
#if defined(PLAIN_DECLARATION)
   // No import attribute: the call links through cdt.imports as wasm-ld's --allow-undefined-file list. The chain's
   // kv_erase returns i32.
   int64_t kv_erase(uint32_t table_id, const void* key, uint32_t key_size);
#elif defined(IMPORT_ATTRIBUTE)
   // The chain's require_auth takes an i64 account name.
   __attribute__((sysio_wasm_import)) void require_auth(uint32_t account);
#elif defined(CXX11_IMPORT_ATTRIBUTE)
   // The chain's current_time returns i64.
   [[sysio::wasm_import]] void current_time();
#else
#error "select a case with -D"
#endif

   void apply(uint64_t receiver, uint64_t, uint64_t) {
#if defined(PLAIN_DECLARATION)
      kv_erase(0, &receiver, sizeof(receiver));
#elif defined(IMPORT_ATTRIBUTE)
      require_auth(static_cast<uint32_t>(receiver));
#else
      current_time();
#endif
   }
}
