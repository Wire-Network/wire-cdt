#include <sysio/sysio.hpp>
#include <sysio/asset.hpp>

using namespace sysio;

CONTRACT transfer_contract : public contract {
   public:
      using contract::contract;

      ACTION transfer(name from, name to, asset quantity, std::string memo) {
         require_recipient(from);
         print_fmt("transfered : {} -> {} ? {} ({})\n", from, to, quantity, memo);
      }
      ACTION transfer2(name from, name to, asset quantity, std::string memo) {
         require_recipient(from);
         print_fmt("transfered : {} -> {} ? {} ({})\n", from, to, quantity, memo);
      }
      ACTION transfer3(name from, name to, asset quantity, std::string memo) {
         require_recipient(from);
         print_fmt("transfered : {} -> {} ? {} ({})\n", from, to, quantity, memo);
      }

      using transfer_action = action_wrapper<"transfer"_n, &transfer_contract::transfer>;
      using transfer2_action = action_wrapper<"transfer2"_n, &transfer_contract::transfer2>;
      using transfer3_action = action_wrapper<"transfer3"_n, &transfer_contract::transfer3>;
};
