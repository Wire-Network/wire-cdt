cmake_minimum_required(VERSION 3.16)
project(contract_abi_incremental LANGUAGES CXX)

# Exercise one configuration with its WASMs beside the ABI files on all generators.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "$<1:${CMAKE_CURRENT_BINARY_DIR}>")
find_package(cdt REQUIRED)
set(hello_dir "${CDT_SOURCE_DIR}/examples/hello")
add_contract(hello hello "${hello_dir}/src/hello.cpp")
target_include_directories(hello PRIVATE "${hello_dir}/include")
target_ricardian_directory(hello "${hello_dir}/ricardian")

set(multidir "${CDT_SOURCE_DIR}/tests/unit/test_contracts/multidir")
add_contract(multidir_contract multidir_contract
   "${multidir}/part_a/multidir_a.cpp" "${multidir}/part_b/multidir_b.cpp")
add_contract(raw_apply raw_apply raw_apply.cpp)
add_subdirectory(handwritten)
set(supplied_abi "${CDT_SOURCE_DIR}/tests/unit/test_contracts/capi/capi_tests.abi")
add_custom_command(OUTPUT handwritten/handwritten.abi
   COMMAND ${CMAKE_COMMAND} -E copy "${supplied_abi}" handwritten/handwritten.abi
   DEPENDS "${supplied_abi}" VERBATIM)
add_custom_target(handwritten_abi DEPENDS handwritten/handwritten.abi)

add_custom_command(OUTPUT hello-copy.abi
   COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_BINARY_DIR}/hello.abi" hello-copy.abi
   DEPENDS hello "${CMAKE_CURRENT_BINARY_DIR}/hello.abi" VERBATIM)
add_custom_target(consume_abi DEPENDS hello-copy.abi)
