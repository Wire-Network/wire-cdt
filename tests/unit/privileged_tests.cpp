/**
 *  @file
 *  @copyright defined in sysio.cdt/LICENSE.txt
 */

#include <sysio/tester.hpp>

#include <cstring>
#include <type_traits>

using namespace sysio::native;

/// Pin argument forwarding, the returned byte count, and abort propagation through the native retire_account.
/// The C++ wrapper in privileged.hpp cannot share a translation unit with the C headers the tester includes, so the
/// toolchain build-pass tests compile it, and wire-sysio's unit tests run it against a chain.
SYSIO_TEST_BEGIN(retire_account_test)
   using c_retire_function = int64_t (*)(capi_name, capi_name);
   static_assert(std::is_same_v<decltype(&::retire_account), c_retire_function>);

   constexpr int64_t remaining_bytes = 368;
   constexpr char abort_message[] = "retire_account host abort";
   constexpr capi_name account = "alice"_n.value;
   constexpr capi_name payer = "sysio"_n.value;
   const auto previous = intrinsics::get_intrinsic<intrinsics::retire_account>();

   uint32_t calls = 0;
   intrinsics::set_intrinsic<intrinsics::retire_account>(
      [&](capi_name forwarded_account, capi_name forwarded_payer) -> int64_t {
         CHECK_EQUAL(forwarded_account, account)
         CHECK_EQUAL(forwarded_payer, payer)
         ++calls;
         return remaining_bytes;
      });
   CHECK_EQUAL(::retire_account(account, payer), remaining_bytes)
   CHECK_EQUAL(calls, 1u)

   intrinsics::set_intrinsic<intrinsics::retire_account>(
      [&](capi_name, capi_name) -> int64_t {
         sysio::check(false, abort_message);
         return 0;
      });
   CHECK_ASSERT(abort_message, ([&]() { ::retire_account(account, payer); }))

   intrinsics::set_intrinsic<intrinsics::retire_account>(previous);
SYSIO_TEST_END

int main(int argc, char* argv[]) {
   bool verbose = false;
   if( argc >= 2 && std::strcmp( argv[1], "-v" ) == 0 ) {
      verbose = true;
   }
   silence_output(!verbose);

   SYSIO_TEST(retire_account_test)
   return has_failed();
}
