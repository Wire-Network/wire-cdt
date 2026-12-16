// Verifies that a contract links when it declares chain host functions itself with the chain's types, with and without
// the import attribute. build-fail/host_import_type declares the same functions with other types.

#include <stdint.h>

extern "C" {
   int32_t kv_erase(uint32_t table_id, const void* key, uint32_t key_size);
   __attribute__((sysio_wasm_import)) void require_auth(uint64_t account);
   [[sysio::wasm_import]] uint64_t current_time();

   void apply(uint64_t receiver, uint64_t, uint64_t) {
      require_auth(receiver);
      const uint64_t now = current_time();
      kv_erase(0, &now, sizeof(now));
   }
}
