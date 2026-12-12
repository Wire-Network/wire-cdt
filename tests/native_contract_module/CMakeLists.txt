cmake_minimum_required(VERSION 3.19)
project(cdt_native_contract_module LANGUAGES CXX)

# Match wire-sysio's language mode; current sysiolib headers use C++20 concepts.
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(cdt REQUIRED)

# A contract module built with the public macro, and a program that loads it and provides its host functions.
add_native_contract(TARGET module_native SOURCES module.cpp)
add_executable(run_module run_module.cpp)
set_target_properties(run_module PROPERTIES ENABLE_EXPORTS ON)
target_link_libraries(run_module PRIVATE ${CMAKE_DL_LIBS})

# The program provides only the host functions the module's actions call, so drop the sysiolib code they do not use. It
# refers to other host functions, some of which are resolved when the module loads.
target_compile_options(module_native PRIVATE -fvisibility=hidden -ffunction-sections -fdata-sections)
if(APPLE)
   target_link_options(module_native PRIVATE -Wl,-dead_strip)
else()
   target_link_options(module_native PRIVATE -Wl,--gc-sections)
   # Unwinding from the module into the program needs the one shared unwinder the module links.
   target_link_libraries(run_module PRIVATE gcc_s stdc++)
endif()
