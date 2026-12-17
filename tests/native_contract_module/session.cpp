// Built as an ordinary library, without the headers add_native_contract() force-includes.
#include "session.hpp"

void session::abort() { was_aborted = true; }
