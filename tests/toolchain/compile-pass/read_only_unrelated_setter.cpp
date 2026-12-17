// A read-only action may call a method that shares its name with sysio::set_blockchain_parameters: the read-only check
// refuses only the libsysio function.
#include <sysio/sysio.hpp>
#include <sysio/privileged.hpp>

namespace preview {
   /// A local model whose setter only assigns a field.
   struct model {
      uint32_t limit = 0;
      void set_blockchain_parameters( uint32_t value ) { limit = value; }
   };
}

class [[sysio::contract]] read_only_unrelated_setter : public sysio::contract {
 public:
   using sysio::contract::contract;

   [[sysio::action, sysio::read_only]]
   uint32_t preview( uint32_t n ) {
      preview::model m;
      m.set_blockchain_parameters( n );
      return m.limit;
   }
};
