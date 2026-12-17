macro(add_unit_test TEST_NAME)
   add_test( ${TEST_NAME} ${CMAKE_BINARY_DIR}/tests/unit/${TEST_NAME} )
   set_property(TEST ${TEST_NAME} PROPERTY LABELS unit_tests)
endmacro()

add_unit_test( asset_tests )
add_unit_test( base64_tests )
add_unit_test( compiler_builtins_tests )
add_unit_test( binary_extension_tests )
add_unit_test( crt_tests )
add_unit_test( crypto_tests )
add_unit_test( crypto_ext_tests )
add_unit_test( datastream_tests )
add_unit_test( dispatcher_tests )
add_unit_test( fixed_bytes_tests )
add_unit_test( name_tests )
add_unit_test( basic_name_tests )
add_unit_test( slug_name_tests )
add_unit_test( rope_tests )
add_unit_test( print_tests )
add_unit_test( privileged_tests )
add_unit_test( protobuf_wire_tests )
add_unit_test( serialize_tests )
add_unit_test( symbol_tests )
add_unit_test( system_tests )
add_unit_test( time_tests )
add_unit_test( varint_tests )
add_unit_test( vector_tests )
add_unit_test( kv_table_tests )
add_unit_test( kv_cached_tests )
add_unit_test( kv_multi_index_tests )
add_unit_test( kv_mock_tests )
add_unit_test( kv_secondary_key_tests )

add_test( NAME toolchain_tests COMMAND ${CMAKE_BINARY_DIR}/tools/toolchain-tester/toolchain-tester ${CMAKE_SOURCE_DIR}/tests/toolchain --cdt ${CMAKE_BINARY_DIR}/bin --verbose )
set_property(TEST toolchain_tests PROPERTY LABELS toolchain_tests)

# Native modules use the host compiler and do not need ENABLE_NATIVE_COMPILER's
# native archives. Reset the nested cache so compiler/generator changes cannot
# discard the selected CDT package or reuse an incompatible build directory.
foreach(_native_project native_contract_types native_contract_dispatch)
   add_test(NAME ${_native_project}_setup
      COMMAND ${CMAKE_COMMAND} -E rm -rf ${CMAKE_CURRENT_BINARY_DIR}/${_native_project})
   set_tests_properties(${_native_project}_setup PROPERTIES
      FIXTURES_SETUP ${_native_project}
      LABELS toolchain_tests)
   add_test(NAME ${_native_project}_tests
      COMMAND ${CMAKE_CTEST_COMMAND} --build-and-test
         ${CMAKE_CURRENT_SOURCE_DIR}/${_native_project}
         ${CMAKE_CURRENT_BINARY_DIR}/${_native_project}
         --build-generator "${CMAKE_GENERATOR}"
         --build-options
            -Dcdt_DIR=${CMAKE_BINARY_DIR}/lib/cmake/cdt
            -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
            -DCDT_CONTRACT_INCLUDE_PATH=${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/include
         --test-command ${CMAKE_CTEST_COMMAND} --output-on-failure
   )
   set_tests_properties(${_native_project}_tests PROPERTIES
      FIXTURES_REQUIRED ${_native_project}
      LABELS toolchain_tests)
endforeach()

add_test(NAME native_contract_module_setup
   COMMAND ${CMAKE_COMMAND} -E rm -rf ${CMAKE_CURRENT_BINARY_DIR}/native_contract_module)
set_tests_properties(native_contract_module_setup PROPERTIES
   FIXTURES_SETUP native_contract_module
   LABELS toolchain_tests)
add_test(NAME native_contract_module_tests
   COMMAND ${CMAKE_CTEST_COMMAND} --build-and-test
      ${CMAKE_CURRENT_SOURCE_DIR}/native_contract_module
      ${CMAKE_CURRENT_BINARY_DIR}/native_contract_module
      --build-generator "${CMAKE_GENERATOR}"
      --build-options
         -Dcdt_DIR=${CMAKE_BINARY_DIR}/lib/cmake/cdt
         -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
         -DCDT_CONTRACT_INCLUDE_PATH=${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/include
      --test-command run_module
         ${CMAKE_CURRENT_BINARY_DIR}/native_contract_module/module_native.so
         ${CMAKE_CURRENT_BINARY_DIR}/native_contract_module/own_fmt_first.so
         ${CMAKE_CURRENT_BINARY_DIR}/native_contract_module/own_fmt_last.so
)
set_tests_properties(native_contract_module_tests PROPERTIES
   FIXTURES_REQUIRED native_contract_module
   LABELS toolchain_tests)

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/unit/version_tests.sh ${CMAKE_BINARY_DIR}/tests/unit/version_tests.sh COPYONLY)
add_test(NAME version_tests COMMAND ${CMAKE_BINARY_DIR}/tests/unit/version_tests.sh "${VERSION_FULL}" WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_property(TEST version_tests PROPERTY LABELS unit_tests)

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/unit/native_print_division_tests.sh ${CMAKE_BINARY_DIR}/tests/unit/native_print_division_tests.sh COPYONLY)
add_test(NAME native_print_division_tests COMMAND ${CMAKE_BINARY_DIR}/tests/unit/native_print_division_tests.sh "${CMAKE_BINARY_DIR}" WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_property(TEST native_print_division_tests PROPERTY LABELS unit_tests)

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/unit/abi_version_tests.sh ${CMAKE_BINARY_DIR}/tests/unit/abi_version_tests.sh COPYONLY)
add_test(NAME abi_version_tests COMMAND ${CMAKE_BINARY_DIR}/tests/unit/abi_version_tests.sh "${CMAKE_BINARY_DIR}" "${CMAKE_SOURCE_DIR}" "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/include" WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_property(TEST abi_version_tests PROPERTY LABELS unit_tests)

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/unit/dispatch_receiver_tests.sh ${CMAKE_BINARY_DIR}/tests/unit/dispatch_receiver_tests.sh COPYONLY)
add_test(NAME dispatch_receiver_tests COMMAND ${CMAKE_BINARY_DIR}/tests/unit/dispatch_receiver_tests.sh "${CMAKE_BINARY_DIR}" WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_property(TEST dispatch_receiver_tests PROPERTY LABELS unit_tests)

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/unit/multidir_contract_tests.sh ${CMAKE_BINARY_DIR}/tests/unit/multidir_contract_tests.sh COPYONLY)
add_test(NAME multidir_contract_tests COMMAND ${CMAKE_BINARY_DIR}/tests/unit/multidir_contract_tests.sh "${CMAKE_BINARY_DIR}" WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_property(TEST multidir_contract_tests PROPERTY LABELS unit_tests)

# cdt-abidiff ABI-version handling — the version must be read from parsed components, not a
# fixed-width suffix read that mis-scores a two-digit minor.
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/unit/abidiff_tests.sh ${CMAKE_BINARY_DIR}/tests/unit/abidiff_tests.sh COPYONLY)
add_test(NAME abidiff_tests COMMAND ${CMAKE_BINARY_DIR}/tests/unit/abidiff_tests.sh "${CMAKE_BINARY_DIR}/bin" WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_property(TEST abidiff_tests PROPERTY LABELS unit_tests)

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/unit/abimerge_tests.sh ${CMAKE_BINARY_DIR}/tests/unit/abimerge_tests.sh COPYONLY)
add_test(NAME abimerge_tests COMMAND ${CMAKE_BINARY_DIR}/tests/unit/abimerge_tests.sh "${CMAKE_BINARY_DIR}/bin" WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_property(TEST abimerge_tests PROPERTY LABELS unit_tests)

# Handler order in the generated apply(): actions by name, notify groups with the wildcard last.
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/unit/dispatch_order_tests.sh ${CMAKE_BINARY_DIR}/tests/unit/dispatch_order_tests.sh COPYONLY)
add_test(NAME dispatch_order_tests COMMAND ${CMAKE_BINARY_DIR}/tests/unit/dispatch_order_tests.sh "${CMAKE_BINARY_DIR}/bin" WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_property(TEST dispatch_order_tests PROPERTY LABELS unit_tests)

# Pre-launch host interface: no CDT-built contract imports a removed host function, and printing imports only
# print_fmt.
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/unit/host_imports_tests.sh ${CMAKE_BINARY_DIR}/tests/unit/host_imports_tests.sh COPYONLY)
add_test(NAME host_imports_tests COMMAND ${CMAKE_BINARY_DIR}/tests/unit/host_imports_tests.sh "${CMAKE_BINARY_DIR}" WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_property(TEST host_imports_tests PROPERTY LABELS unit_tests)

# Staged-header hygiene — every header under <build>/include must still exist in
# libraries/. Catches a stale copy left behind when a source header is deleted.
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/unit/staged_headers_tests.sh ${CMAKE_BINARY_DIR}/tests/unit/staged_headers_tests.sh COPYONLY)
add_test(NAME staged_headers_tests COMMAND ${CMAKE_BINARY_DIR}/tests/unit/staged_headers_tests.sh "${CMAKE_BINARY_DIR}" "${CMAKE_SOURCE_DIR}" "$<BOOL:${ENABLE_NATIVE_COMPILER}>" WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_property(TEST staged_headers_tests PROPERTY LABELS unit_tests)

# sysio-pp (WABT post-pass) regression — guards the WSA-020 / SEC-10
# FillFromSegments out-of-bounds write and basic post-pass correctness.
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/unit/postpass_tests.sh ${CMAKE_BINARY_DIR}/tests/unit/postpass_tests.sh COPYONLY)
add_test(NAME postpass_tests COMMAND ${CMAKE_BINARY_DIR}/tests/unit/postpass_tests.sh "${CMAKE_BINARY_DIR}/bin" WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_property(TEST postpass_tests PROPERTY LABELS unit_tests)

# cdt-ld import check: the module reaches the output only after its imports pass, a refused link leaves the output
# alone, an output such as a symlink to /dev/null stays in place, and -imports=<file> selects the host function list.
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/unit/ld_import_check_tests.sh ${CMAKE_BINARY_DIR}/tests/unit/ld_import_check_tests.sh COPYONLY)
add_test(NAME ld_import_check_tests COMMAND ${CMAKE_BINARY_DIR}/tests/unit/ld_import_check_tests.sh "${CMAKE_BINARY_DIR}/bin" WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_property(TEST ld_import_check_tests PROPERTY LABELS unit_tests)

# toolchain-tester verdicts — a cdt-cpp killed by a signal must fail the case in every kind,
# and "exit-code": 0 must be compared. Drives the real runner against a fake cdt-cpp.
configure_file(
   ${CMAKE_CURRENT_SOURCE_DIR}/unit/toolchain_tester_tests.sh
   ${CMAKE_BINARY_DIR}/tests/unit/toolchain_tester_tests.sh
   COPYONLY)
add_test(
   NAME toolchain_tester_tests
   COMMAND ${CMAKE_BINARY_DIR}/tests/unit/toolchain_tester_tests.sh
      "${CMAKE_BINARY_DIR}/tools/toolchain-tester/toolchain-tester"
   WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_property(TEST toolchain_tester_tests PROPERTY LABELS unit_tests)

configure_file(
   ${CMAKE_CURRENT_SOURCE_DIR}/compiler_preprocessor/run_test.sh
   ${CMAKE_BINARY_DIR}/tests/compiler_preprocessor/run_test.sh
   COPYONLY)
add_test(
   NAME compiler_preprocessor_tests
   COMMAND ${CMAKE_BINARY_DIR}/tests/compiler_preprocessor/run_test.sh
      "${CMAKE_BINARY_DIR}"
      "${CMAKE_CURRENT_SOURCE_DIR}/compiler_preprocessor")
set_property(TEST compiler_preprocessor_tests PROPERTY LABELS toolchain_tests)

configure_file(
   ${CMAKE_CURRENT_SOURCE_DIR}/contract_cache_guard/run_test.sh
   ${CMAKE_BINARY_DIR}/tests/contract_cache_guard/run_test.sh
   COPYONLY)
add_test(
   NAME contract_cache_guard_tests
   COMMAND ${CMAKE_BINARY_DIR}/tests/contract_cache_guard/run_test.sh
      "${CMAKE_BINARY_DIR}"
      "${CMAKE_CURRENT_SOURCE_DIR}/contract_cache_guard")
set_property(TEST contract_cache_guard_tests PROPERTY LABELS toolchain_tests)
set_property(TEST contract_cache_guard_tests PROPERTY SKIP_RETURN_CODE 77)

add_test(NAME ricardian_incremental_tests
   COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/ricardian_incremental_tests.py"
      "${CMAKE_BINARY_DIR}/lib/cmake/cdt" "${CMAKE_SOURCE_DIR}"
      "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/include")
set_property(TEST ricardian_incremental_tests PROPERTY LABELS toolchain_tests)

add_test(NAME contract_abi_incremental_tests
   COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/contract_abi_incremental_tests.py"
      "${CMAKE_BINARY_DIR}/lib/cmake/cdt" "${CMAKE_SOURCE_DIR}"
      "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/include" "${CMAKE_GENERATOR}")
set_property(TEST contract_abi_incremental_tests PROPERTY LABELS toolchain_tests)

# Runs every integration suite on every runtime, through the per-suite, per-runtime entries that
# tests/integration/CMakeLists.txt registers, half the host's processors at a time. The entry reserves that many
# processors, so a parallel ctest of the whole suite counts them.
if (sysio_FOUND)
   include(ProcessorCount)
   ProcessorCount(integration_processors)
   math(EXPR integration_parallel_level "${integration_processors} / 2")
   if (integration_parallel_level LESS 1)
      set(integration_parallel_level 1)
   endif()
   add_test(NAME integration_tests
      COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure --parallel ${integration_parallel_level}
      WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/tests/integration)
   set_property(TEST integration_tests PROPERTY LABELS integration_tests)
   set_property(TEST integration_tests PROPERTY PROCESSORS ${integration_parallel_level})
endif()
