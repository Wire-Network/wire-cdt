include(GNUInstallDirs)

include("${CMAKE_CURRENT_LIST_DIR}/SystemLLVM.cmake")

add_subdirectory("${CMAKE_SOURCE_DIR}/tools" "${CMAKE_BINARY_DIR}/tools")
add_subdirectory("${CMAKE_SOURCE_DIR}/tools/toolchain-tester" "${CMAKE_BINARY_DIR}/tools/toolchain-tester")

add_custom_target(CDTTools ALL)
add_dependencies(CDTTools ${CDT_TOOLS_TARGETS})
