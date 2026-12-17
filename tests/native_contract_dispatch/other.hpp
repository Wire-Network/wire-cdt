#pragma once
#include <sysio/sysio.hpp>

/// Defined in the sources of `other`, which `listener` does not compile.
void defined_in_other_sources();

/// Another contract, whose header defines an action inline. In a debug build, sending that action through its
/// action_wrapper puts the action's body, with its undefined callee, in the sender's object.
class [[sysio::contract("other")]] other : public sysio::contract {
public:
   using contract::contract;

   [[sysio::action]]
   void ping() { defined_in_other_sources(); }

   using ping_action = sysio::action_wrapper<"ping"_n, &other::ping>;
};
