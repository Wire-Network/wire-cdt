#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsign-compare"
#include <boost/test/unit_test.hpp>
#pragma GCC diagnostic pop

#include <sysio/testing/tester.hpp>
#include <sysio/chain/abi_serializer.hpp>

#include <contracts.hpp>

using namespace sysio;
using namespace sysio::chain;
using namespace sysio::testing;

#ifdef NON_VALIDATING_TEST
#define TESTER tester
#else
#define TESTER validating_tester
#endif

BOOST_AUTO_TEST_SUITE(kv_global_tests)

BOOST_FIXTURE_TEST_CASE(kv_global_integration, TESTER) { try {
   produce_blocks(1);
   create_account( "kvglob"_n );
   produce_blocks(1);
   set_code( "kvglob"_n, contracts::kv_global_tests_wasm() );
   set_abi( "kvglob"_n, contracts::kv_global_tests_abi().data() );
   produce_blocks(1);

   // POD (trivially-copyable) path
   push_action( "kvglob"_n, "podsetget"_n,   "kvglob"_n, {} );
   push_action( "kvglob"_n, "getdefault"_n,  "kvglob"_n, {} );
   push_action( "kvglob"_n, "getorcreate"_n, "kvglob"_n, {} );
   push_action( "kvglob"_n, "twonames"_n,    "kvglob"_n, {} );

   // String (non-trivially-copyable) path
   push_action( "kvglob"_n, "strsetget"_n,   "kvglob"_n, {} );
   push_action( "kvglob"_n, "strdefault"_n,  "kvglob"_n, {} );

   // Payer and cross-contract isolation
   push_action( "kvglob"_n, "payertest"_n,   "kvglob"_n, {} );
   push_action( "kvglob"_n, "crossread"_n,   "kvglob"_n, {} );

   // An equal-sized C++ image and packed varuint encode different values.
   const auto account = "kvglob"_n;
   push_action(account, "writerows"_n, account, {});
   const auto* metadata = control->find_account_metadata(account);
   BOOST_REQUIRE(metadata);
   abi_def abi;
   BOOST_REQUIRE(abi_serializer::to_abi(metadata->abi, abi));
   const auto yield = abi_serializer::create_yield_function(fc::seconds(1));
   abi_serializer serializer(abi, yield);
   constexpr uint32_t four_byte_varuint = 1u << 21;
   constexpr uint64_t var_row_id = 1;
   const auto decode_row = [&](name table) {
      const auto bytes = get_row_by_id(account, name{}, table, var_row_id);
      return serializer.binary_to_variant(serializer.get_table_type(table.to_string()), bytes, yield);
   };
   BOOST_CHECK_EQUAL(decode_row("varrows"_n)["value"].as_uint64(), four_byte_varuint);
   BOOST_CHECK_EQUAL(decode_row("hashrows"_n)["hash"].as_string(),
                     "0102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f20");

   BOOST_REQUIRE_EQUAL( validate(), true );
} FC_LOG_AND_RETHROW() }

// Negative: get on unset should assert
BOOST_FIXTURE_TEST_CASE(kv_global_getunset, TESTER) { try {
   produce_blocks(1);
   create_account( "kvglob2"_n );
   produce_blocks(1);
   set_code( "kvglob2"_n, contracts::kv_global_tests_wasm() );
   set_abi( "kvglob2"_n, contracts::kv_global_tests_abi().data() );
   produce_blocks(1);
   BOOST_CHECK_EXCEPTION(
      push_action( "kvglob2"_n, "getunset"_n, "kvglob2"_n, {} ),
      sysio_assert_message_exception,
      sysio_assert_message_is("global does not exist")
   );
} FC_LOG_AND_RETHROW() }

BOOST_AUTO_TEST_SUITE_END()
