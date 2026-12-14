#include "listener.hpp"
#include "other.hpp"

using namespace sysio;

/// Nothing calls this. Like the body of `other::ping`, it must not be in the module.
void unreachable() {
   defined_in_other_sources();
}

void listener::poke(name from) {
   require_recipient("poke"_n, from);
   other::ping_action("other"_n, permission_level{get_self(), "active"_n}).send();
}

name listener::echo(name from) const {
   return from;
}

void listener::onalicetransfer(name from) {
   require_recipient("onalice"_n, from);
}

void listener::ontransfer(name from) {
   require_recipient("onany"_n, from);
}

void listener::onsettle() const {
   require_recipient("onsettle"_n);
}
