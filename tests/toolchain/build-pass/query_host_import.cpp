// Verifies that a query module links with an import the chain does not provide. A query module (--fquery,
// --fquery-server, --fquery-client) runs in wasm-ql, not on the chain, so cdt-ld does not check its imports against
// the chain host functions.

#include <stdint.h>

extern "C" {
   __attribute__((sysio_wasm_import)) void set_output_data(const char* data, uint32_t size);

   void initialize() {}

#if defined(QUERY_SERVER)
   void run_query() { set_output_data("result", 6); }
#else
   void create_query_request() { set_output_data("request", 7); }
   void decode_query_response() {}
   void describe_query_request() {}
   void describe_query_response() {}
#endif
}
