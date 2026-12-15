// Verifies that cdt-ld fails a link whose module imports a function the chain does not provide, and that the
// diagnostic names each such import.
//
// wasm-ld limits undeclared calls to the cdt.imports list, but links any function declared with
// __attribute__((sysio_wasm_import)) or [[sysio::wasm_import]] as an import whatever its name, and any function
// given another import module. cdt-ld checks the linked module's imports: each must be a function of module "env"
// that cdt.imports lists. Each case selects which declarations apply() calls.

#include <sysio/sysio.hpp>

extern "C" {
   __attribute__((sysio_wasm_import)) void not_a_host_function(uint64_t);
   [[sysio::wasm_import]] void also_not_a_host_function(uint64_t);
   // A chain host function's name imported from a module other than "env".
   __attribute__((import_module("other"), import_name("current_time"))) uint64_t current_time_from_other_module();

   void apply(uint64_t receiver, uint64_t code, uint64_t action) {
#if defined(USE_GNU_SPELLING)
      not_a_host_function(receiver);
#elif defined(USE_CXX11_SPELLING)
      also_not_a_host_function(receiver);
#elif defined(USE_OTHER_MODULE)
      sysio::check(current_time_from_other_module() != action, "same value");
#elif defined(USE_ALL)
      not_a_host_function(receiver);
      also_not_a_host_function(code);
      sysio::check(current_time_from_other_module() != action, "same value");
#else
#error "select a case with -DUSE_*"
#endif
   }
}
