#include <boost/test/unit_test.hpp>
#include <sysio/testing/tester.hpp>
#include <sysio/chain/abi_serializer.hpp>

#include <fc/variant_object.hpp>

#include <contracts.hpp>

using namespace sysio;
using namespace sysio::testing;
using namespace sysio::chain;
using namespace fc;

using mvo = fc::mutable_variant_object;

BOOST_AUTO_TEST_SUITE(array_tests)

/// `testpa` takes a `std::array<int,4>` (ABI `int32[4]`) and prints each element; a wrong element count fails to pack.
BOOST_FIXTURE_TEST_CASE( std_array_param, tester ) try {
   create_accounts( { "test"_n } );
   produce_block();
   set_code( "test"_n, contracts::array_tests_wasm() );
   set_abi( "test"_n, contracts::array_tests_abi().data() );
   produce_blocks();

   auto  trace    = push_action("test"_n, "testpa"_n, "test"_n, mvo()("input", {1,2,3,4}));
   auto& con      = trace->action_traces[0].console;
   BOOST_REQUIRE_EQUAL(con, std::string("1 2 3 4 \n"));
   produce_block();

   BOOST_CHECK_EXCEPTION( push_action("test"_n, "testpa"_n, "test"_n, mvo()("input", {1,2,3})),
                          pack_exception,
                          fc_exception_message_starts_with("Incorrect number of values provided (3) for fixed-size (4) array type"));
   BOOST_CHECK_EXCEPTION( push_action("test"_n, "testpa"_n, "test"_n, mvo()("input", {1,2,3,4,5})),
                          pack_exception,
                          fc_exception_message_starts_with("Incorrect number of values provided (5) for fixed-size (4) array type"));

   produce_block();
} FC_LOG_AND_RETHROW()

/// `testre` takes and returns a `std::array<int,4>`; the action return value is each input element plus one.
BOOST_FIXTURE_TEST_CASE( std_array_return_value, tester ) try {
   create_accounts( { "test"_n } );
   produce_block();
   set_code( "test"_n, contracts::array_tests_wasm() );
   set_abi( "test"_n, contracts::array_tests_abi().data() );
   produce_blocks();

   auto  trace    = push_action("test"_n, "testre"_n, "test"_n, mvo()("input", {1, 2, 3, 4}));
   auto& rv       = trace->action_traces[0].return_value;
   auto  actual   = fc::raw::unpack<std::array<int, 4>>(rv);
   auto  expected = std::array<int, 4>{2, 3, 4, 5};
   BOOST_REQUIRE(actual == expected);
} FC_LOG_AND_RETHROW()

/// `testrev` takes and returns a `std::vector<int>`; the action return value is each input element plus one.
BOOST_FIXTURE_TEST_CASE( std_vector_return_value, tester ) try {
   create_accounts( { "test"_n } );
   produce_block();
   set_code( "test"_n, contracts::array_tests_wasm() );
   set_abi( "test"_n, contracts::array_tests_abi().data() );
   produce_blocks();

   auto  trace    = push_action("test"_n, "testrev"_n, "test"_n, mvo()("input", {1, 2, 3, 4}));
   auto& rv       = trace->action_traces[0].return_value;
   auto  actual   = fc::raw::unpack<std::vector<int>>(rv);
   auto  expected = std::vector<int>{2, 3, 4, 5};
   BOOST_REQUIRE(actual == expected);
} FC_LOG_AND_RETHROW()

BOOST_AUTO_TEST_SUITE_END()
