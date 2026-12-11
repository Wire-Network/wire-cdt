#include <hello.hpp>

[[sysio::action]]
void hello::hi( name nm ) {
   print_fmt("Name : {}\n", nm);
}

[[sysio::action]]
void hello::check( name nm ) {
   print_fmt("Name : {}\n", nm);
   sysio::check(nm == "hello"_n, "check name not equal to `hello`");
}

// Checks the input param `nm` and returns serialized std::pair<int, std::string> instance.
[[sysio::action]]
std::pair<int, std::string> hello::checkwithrv( name nm ) {
   print_fmt("Name : {}\n", nm);

   std::pair<int, std::string> results = {0, "NOP"};
   if (nm == "hello"_n) {
      results = {0, "Validation has passed."};
   }
   else {
      results = {1, "Input param `name` not equal to `hello`."};
   }
   return results; // the `set_action_return_value` intrinsic is invoked automatically here
}
