#include <sysio/sysio.hpp>
#include <sysio/transaction.hpp>

#include "transfer.hpp" 

using namespace sysio;

class [[sysio::contract]] simple_tests : public contract {
   public:
      using contract::contract;

      [[sysio::action]] 
      void test1(name nm) {
         check(nm == "bucky"_n, "not bucky");
      }

      [[sysio::action]] 
      void test2(int arg0, std::string arg1) {
         check(arg0 == 33, "33 does not match");
         check(arg1 == "some string", "some string does not match");
      }

      [[sysio::action("test4")]] 
      void test4(name to) {
         transfer_contract::transfer_action trans("sysio.token"_n, {_self, "active"_n});
         trans.send(_self, to, asset{100, {"TST", 4}}, "memo");
      }

      [[sysio::action]] 
      void test5(name to) {
         transfer_contract::transfer_action trans("someone"_n, {_self, "active"_n});
         trans.send(_self, to, asset{100, {"TST", 4}}, "memo");
      }

      [[sysio::action]] 
      void testa(name to) {
         transfer_contract::transfer2_action trans("someone"_n, {_self, "active"_n});
         trans.send(_self, to, asset{100, {"TST", 4}}, "memo");
      }

      [[sysio::action]] 
      void testb(name to) {
         transfer_contract::transfer3_action trans("someone"_n, {_self, "active"_n});
         trans.send(_self, to, asset{100, {"TST", 4}}, "memo");
      }

      [[sysio::action]] 
      void testc(name nm) {
         check(nm == "bucky"_n, "should be bucky");
      }

      [[sysio::on_notify("sysio.token::transfer")]]
      void on_transfer(name from, name to, asset quant, std::string memo) {
         check(get_first_receiver() == "sysio.token"_n, "should be sysio.token");
         print_fmt("On notify : {} {} {} {}", from, to, quant, memo);
      }

      [[sysio::on_notify("*::transfer")]] 
      void on_transfer2(name from, name to, asset quant, std::string memo) {
         check(get_first_receiver() != "sysio.token"_n, "should not be sysio.token");
         print_fmt("On notify 2 : {} {} {} {}", from, to, quant, memo);
      }

      [[sysio::on_notify("*::transfer2")]] 
      void on_transfer3(name from, name to, asset quant, std::string memo) {
         print_fmt("On notify 3 : {} {} {} {}", from, to, quant, memo);
      }
};

extern "C" bool pre_dispatch(name self, name original_receiver, name action) {
   print_fmt("pre_dispatch : {} {} {}\n", self, original_receiver, action);
   name nm;
   read_action_data((char*)&nm, sizeof(nm));
   if (nm == "quit"_n) {
      return false;
   }
   return true;
}

extern "C" void post_dispatch(name self, name original_receiver, name action) {
   print_fmt("post_dispatch : {} {} {}\n", self, original_receiver, action);
   std::set<name> valid_actions = {"test1"_n, "test2"_n, "test4"_n, "test5"_n};
   check(valid_actions.count(action) == 0, "valid action should have dispatched");
   check(self == "sysio"_n, "should only be sysio for action failures");
}
