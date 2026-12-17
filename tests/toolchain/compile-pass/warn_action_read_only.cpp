#include <sysio/sysio.hpp>
#include <sysio/privileged.hpp>

using namespace sysio;

class [[sysio::contract]] warn_action_read_only : public contract {
  public:
      using contract::contract;
      
      [[sysio::action, sysio::read_only]]
      void test1( name user ) {
         set_resource_limits( user, 0, 0, 0 );
      }
};
