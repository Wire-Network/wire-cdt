cmake_minimum_required( VERSION 3.5 )

set(SYSIO_VERSION_MIN "1.0")
set(SYSIO_VERSION_SOFT_MAX "5.0")
#set(SYSIO_VERSION_HARD_MAX "")

find_package(sysio)

find_path(GMP_INCLUDE_DIR NAMES gmp.h)
find_library(GMP_LIBRARY gmp)

### Check the version of sysio
set(VERSION_MATCH_ERROR_MSG "")
SYSIO_CHECK_VERSION(VERSION_OUTPUT "${SYSIO_VERSION}"
                                   "${SYSIO_VERSION_MIN}"
                                   "${SYSIO_VERSION_SOFT_MAX}"
                                   "${SYSIO_VERSION_HARD_MAX}"
                                   VERSION_MATCH_ERROR_MSG)
if(VERSION_OUTPUT STREQUAL "MATCH")
   message(STATUS "Using wire-sysio version ${SYSIO_VERSION}")
elseif(VERSION_OUTPUT STREQUAL "WARN")
   message(WARNING "Using wire-sysio version ${SYSIO_VERSION} even though it exceeds the maximum supported version of ${SYSIO_VERSION_SOFT_MAX}; continuing with configuration, however build may fail.\nIt is recommended to use Leap version ${SYSIO_VERSION_SOFT_MAX}.x")
else() # INVALID OR MISMATCH
   message(FATAL_ERROR "Found wire-sysio version ${SYSIO_VERSION} but it does not satisfy version requirements: ${VERSION_MATCH_ERROR_MSG}\nPlease use Leap version ${SYSIO_VERSION_SOFT_MAX}.x")
endif(VERSION_OUTPUT STREQUAL "MATCH")


enable_testing()

configure_file(${CMAKE_SOURCE_DIR}/contracts.hpp.in ${CMAKE_BINARY_DIR}/contracts.hpp)

include_directories(${CMAKE_BINARY_DIR})

file(GLOB INT_TESTS "*.cpp" "*.hpp")

add_sysio_test_executable( integration_tests ${INT_TESTS} )

target_link_libraries( integration_tests ${GMP_LIBRARY} )

# The suites run on every WASM runtime the wire-sysio build enables, except native-module, which runs native
# contract builds these tests do not produce.
set(INTEGRATION_TEST_RUNTIMES ${SYSIO_WASM_RUNTIMES})
list(REMOVE_ITEM INTEGRATION_TEST_RUNTIMES native-module)
if(NOT INTEGRATION_TEST_RUNTIMES)
   message(FATAL_ERROR "wire-sysio ${SYSIO_VERSION} enables no WASM runtime the integration tests can run on")
endif()
message(STATUS "Integration test runtimes: ${INTEGRATION_TEST_RUNTIMES}")

foreach(TEST_SUITE ${INT_TESTS}) # create an independent target for each test suite
  execute_process(COMMAND bash -c "grep -E 'BOOST_AUTO_TEST_SUITE\\s*[(]' ${TEST_SUITE} | grep -vE '//.*BOOST_AUTO_TEST_SUITE\\s*[(]' | cut -d ')' -f 1 | cut -d '(' -f 2" OUTPUT_VARIABLE SUITE_NAME OUTPUT_STRIP_TRAILING_WHITESPACE) # get the test suite name from the *.cpp file
  if (NOT "" STREQUAL "${SUITE_NAME}") # ignore empty lines
    execute_process(COMMAND bash -c "echo ${SUITE_NAME} | sed -e 's/s$//' | sed -e 's/_test$//'" OUTPUT_VARIABLE TRIMMED_SUITE_NAME OUTPUT_STRIP_TRAILING_WHITESPACE) # trim "_test" or "_tests" from the end of ${SUITE_NAME}
    # One entry per suite per runtime, <suite>_integration_test_<runtime>, labeled with the runtime.
    # To see the blockchain log, put "--verbose" after "--", i.e. "integration_tests -- --sys-vm --verbose".
    foreach(RUNTIME ${INTEGRATION_TEST_RUNTIMES})
      set(TEST_NAME ${TRIMMED_SUITE_NAME}_integration_test_${RUNTIME})
      add_test(NAME ${TEST_NAME} COMMAND integration_tests --run_test=${SUITE_NAME} --report_level=detailed --color_output -- --${RUNTIME})
      set_tests_properties(${TEST_NAME} PROPERTIES LABELS "integration_tests;${RUNTIME}")
    endforeach()
  endif()
endforeach(TEST_SUITE)
