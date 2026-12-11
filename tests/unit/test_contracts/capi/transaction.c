#include <sysio/transaction.h>
#include <stddef.h>

void test_transaction( void ) {
   read_transaction(NULL, 0);
   get_action(0, NULL, 0);
}
