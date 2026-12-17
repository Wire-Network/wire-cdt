#include <sysio/crypto.h>
#include <stddef.h>

void test_crypto( void ) {
   assert_sha256( NULL, 0, NULL, 0 );
   assert_sha1( NULL, 0, NULL, 0 );
   assert_sha512( NULL, 0, NULL, 0 );
   assert_ripemd160( NULL, 0, NULL, 0 );
   sha256( NULL, 0, NULL, 0 );
   sha1( NULL, 0, NULL, 0 );
   sha512( NULL, 0, NULL, 0 );
   ripemd160( NULL, 0, NULL, 0 );
   recover_key( NULL, 0, NULL, 0, NULL, 0 );
   assert_recover_key( NULL, 0, NULL, 0, NULL, 0 );
}
