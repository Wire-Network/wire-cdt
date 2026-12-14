cmake_minimum_required(VERSION 3.19)
project(cdt_native_contract_dispatch LANGUAGES CXX)

# Match wire-sysio's language mode; current sysiolib headers use C++20 concepts.
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# wire-sysio builds native modules only in Debug. Debug information is also what makes clang emit other::ping (see
# other.hpp), which nothing calls.
set(CMAKE_BUILD_TYPE Debug)

find_package(cdt REQUIRED)

# Load a module built by add_native_contract() the way the native-module runtime does, and check where its
# generated apply() sends actions and notifications.
add_native_contract(
   TARGET          listener_native
   SOURCES         listener.cpp
   INCLUDE_DIRS    ${CMAKE_CURRENT_SOURCE_DIR}
   CONTRACT_CLASS  "listener"
   HEADERS         "listener.hpp"
   ABI_FILE        ${CMAKE_CURRENT_SOURCE_DIR}/listener.abi
   NOTIFY_DISPATCH "*::transfer:ontransfer"
                   "alice::transfer:onalicetransfer"
                   "alice::settle:onsettle"
)

# The host executable provides the intrinsics the module leaves undefined.
add_executable(module_host module_host.cpp)
set_target_properties(module_host PROPERTIES ENABLE_EXPORTS ON)
target_link_libraries(module_host PRIVATE ${CMAKE_DL_LIBS})

# Where the compiler has LeakSanitizer, memory a failed handler leaves behind fails the test.
include(CheckLinkerFlag)
check_linker_flag(CXX -fsanitize=leak HAVE_LEAK_SANITIZER)
if(HAVE_LEAK_SANITIZER)
   target_link_options(module_host PRIVATE -fsanitize=leak)
endif()

enable_testing()
add_test(NAME dispatch COMMAND module_host $<TARGET_FILE:listener_native>)
