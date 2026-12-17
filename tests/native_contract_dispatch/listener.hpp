#pragma once
#include <sysio/sysio.hpp>

/// The contract under test. Each handler reports itself to the host with `require_recipient`.
class [[sysio::contract("listener")]] listener : public sysio::contract {
public:
   using contract::contract;

   /// Sends `other::ping`.
   [[sysio::action]]
   void poke(sysio::name from);

   /// Returns its argument.
   [[sysio::action]]
   sysio::name echo(sysio::name from) const;

   /// Reads only the first of the notified action's fields.
   [[sysio::on_notify("alice::transfer")]]
   void onalicetransfer(sysio::name from);

   [[sysio::on_notify("*::transfer")]]
   void ontransfer(sysio::name from);

   /// Reads none of the notified action's fields.
   [[sysio::on_notify("alice::settle")]]
   void onsettle() const;
};
