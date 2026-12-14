cmake_minimum_required(VERSION 3.19)
project(cdt_native_contract_module LANGUAGES CXX)

# Match wire-sysio's language mode; current sysiolib headers use C++20 concepts.
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(cdt REQUIRED)

# Contract modules built with the public macro, and a program that loads them and provides their host functions.
add_native_contract(TARGET module_native SOURCES module.cpp)
add_native_contract(TARGET own_fmt_first SOURCES own_fmt.cpp)
add_native_contract(TARGET own_fmt_last SOURCES own_fmt.cpp)
add_executable(run_module run_module.cpp)
set_target_properties(run_module PROPERTIES ENABLE_EXPORTS ON)
target_link_libraries(run_module PRIVATE ${CMAKE_DL_LIBS})

# A library of the contract's that is not built with add_native_contract().
add_library(session STATIC session.cpp)
set_target_properties(session PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(module_native PRIVATE session)

# The fmt of own_fmt.cpp, header-only: the CDT's bundled copy with upstream's names put back. See
# libraries/sysiolib/core/sysio/fmt/README.md.
set(cdt_libraries ${CMAKE_CURRENT_SOURCE_DIR}/../../libraries)
set(own_fmt_dir ${CMAKE_CURRENT_BINARY_DIR}/own_fmt)
foreach(header sysiolib/core/sysio/fmt/base.h native/fmt/format.h native/fmt/format-inl.h)
   file(READ ${cdt_libraries}/${header} text)
   string(REPLACE "#include <sysio/fmt/base.h>" "#include \"base.h\"" text "${text}")
   string(REPLACE "SYSIO_FMT_" "FMT_" text "${text}")
   string(REPLACE "sysio_fmt" "fmt" text "${text}")
   get_filename_component(name ${header} NAME)
   file(WRITE ${own_fmt_dir}/fmt/${name} "${text}")
endforeach()
foreach(module own_fmt_first own_fmt_last)
   target_include_directories(${module} PRIVATE ${own_fmt_dir})
   target_compile_definitions(${module} PRIVATE FMT_HEADER_ONLY=1)
endforeach()
target_compile_definitions(own_fmt_first PRIVATE OWN_FMT_FIRST)

# The program provides only the host functions the modules' actions call, so drop the sysiolib code they do not use. It
# refers to other host functions, some of which are resolved when a module loads.
foreach(module module_native own_fmt_first own_fmt_last)
   target_compile_options(${module} PRIVATE -fvisibility=hidden -ffunction-sections -fdata-sections)
   if(APPLE)
      target_link_options(${module} PRIVATE -Wl,-dead_strip)
   else()
      target_link_options(${module} PRIVATE -Wl,--gc-sections)
   endif()
endforeach()
# End the program at undefined behavior the sanitizer finds in the sysiolib headers.
target_compile_options(module_native PRIVATE -fsanitize=undefined -fsanitize-trap=undefined)
if(NOT APPLE)
   # Unwinding from a module into the program needs the one shared unwinder the modules link.
   target_link_libraries(run_module PRIVATE gcc_s stdc++)
endif()
