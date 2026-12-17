project(cdt_tools)

set(CDT_TOOLS_BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}")
set(CDT_TOOLS_BIN_DIR "${CDT_TOOLS_BINARY_DIR}/bin")
set_property(GLOBAL PROPERTY CDT_TOOLS_TARGETS "")

list(APPEND CMAKE_MODULE_PATH ${LLVM_DIR})
include(AddLLVM)

find_program(SCCACHE_FOUND sccache)
if (SCCACHE_FOUND)
   message(STATUS "Using sccache")
   set_property(GLOBAL PROPERTY RULE_LAUNCH_COMPILE sccache)
else()
   find_program(CCACHE_FOUND ccache)
   if (CCACHE_FOUND)
      message(STATUS "Using ccache")
      set_property(GLOBAL PROPERTY RULE_LAUNCH_COMPILE ccache)
   endif()
endif()

include_directories(${LLVM_INCLUDE_DIRS})
link_directories(${LLVM_LIBRARY_DIRS})
add_definitions(${LLVM_DEFINITIONS})

file(MAKE_DIRECTORY ${CDT_TOOLS_BIN_DIR})

set(SYSIO_STACK_SIZE 8192)
function(cdt_register_tool_target name)
   if(TARGET ${name})
      set_property(GLOBAL APPEND PROPERTY CDT_TOOLS_TARGETS ${name})
   else()
      message(WARNING "Cannot register missing CDT tool target '${name}'")
   endif()
endfunction()

macro (add_tool name)
   set(LLVM_LINK_COMPONENTS support)

   include_directories(include)

   add_executable(${name} ${CDT_TOOLS_BINARY_DIR}/${name}.cpp)
   set_property(TARGET ${name} PROPERTY CXX_STANDARD 23)
   target_compile_options(${name} PRIVATE -fexceptions -fno-rtti)
   target_include_directories(${name} PUBLIC
      ${CDT_TOOLS_BINARY_DIR}
      ${CMAKE_CURRENT_SOURCE_DIR}
      ${CMAKE_CURRENT_SOURCE_DIR}/../include
      ${LLVM_INCLUDE_DIRS}
      ${CLANG_INCLUDE_DIRS}
   )
   target_include_directories(${name} SYSTEM PUBLIC
      ${CMAKE_CURRENT_SOURCE_DIR}/../jsoncons/include
   )
   target_link_libraries(${name}
     LLVM
   )

   add_custom_command( TARGET ${name} POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:${name}> ${CDT_TOOLS_BIN_DIR}/ )
   cdt_register_tool_target(${name})
endmacro()

# Build plugins (sysio_attrs and sysio_codegen)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../plugins/sysio ${CMAKE_CURRENT_BINARY_DIR}/sysio_plugins)

# Build orchestrator tool
add_subdirectory(codegen)

add_subdirectory(abidiff)
add_subdirectory(cc)
add_subdirectory(ld)
add_subdirectory(init)
# WABT-derived sysio-pp + converters. De-vendored onto the vcpkg `wabt` port
# (SEC-10 / WSA-020); replaces the old add_subdirectory(external) which built a
# 2018-era vendored WABT source copy.
add_subdirectory(post-pass)
add_subdirectory(protoc-gen-zpp)

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/include/compiler_options.hpp.in ${CDT_TOOLS_BINARY_DIR}/compiler_options.hpp)

get_property(CDT_TOOLS_TARGETS GLOBAL PROPERTY CDT_TOOLS_TARGETS)
set(CDT_TOOLS_TARGETS ${CDT_TOOLS_TARGETS} PARENT_SCOPE)
