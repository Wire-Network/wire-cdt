#include <sysio/system.h>
#include <stddef.h>

void test_system( void ) {
   current_time();
   is_feature_activated(NULL, 0);
   get_sender();
   get_ram_usage(0);
   // These never return; each in its own branch so every one is referenced.
   if (current_time() == 1) sysio_assert_message(NULL, 0);
   if (current_time() == 2) sysio_assert_code(0);
   sysio_exit(0);
}
