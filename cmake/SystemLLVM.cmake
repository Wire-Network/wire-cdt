option(CDT_REQUIRE_RELEASE_LLVM "Require the LLVM version selected for published CDT releases" OFF)
set(CDT_LLD_BIN_DIR "" CACHE PATH "Directory of the LLD tools when installed separately from LLVM")

find_package(LLVM 23.1 CONFIG REQUIRED HINTS /usr/lib/llvm-23)
if(NOT LLVM_VERSION_MAJOR EQUAL 23 OR NOT LLVM_VERSION_MINOR EQUAL 1)
   message(FATAL_ERROR "CDT requires LLVM 23.1.x, found ${LLVM_PACKAGE_VERSION} in ${LLVM_DIR}")
endif()
if(LLVM_PACKAGE_VERSION MATCHES "[^0-9.]")
   message(FATAL_ERROR "CDT requires a stable LLVM release, found ${LLVM_PACKAGE_VERSION}")
endif()
if(CDT_REQUIRE_RELEASE_LLVM AND NOT LLVM_PACKAGE_VERSION VERSION_EQUAL "23.1.7")
   message(FATAL_ERROR "CDT releases require LLVM 23.1.7, found ${LLVM_PACKAGE_VERSION} in ${LLVM_DIR}")
endif()

find_package(Clang "${LLVM_PACKAGE_VERSION}" EXACT CONFIG REQUIRED HINTS "${LLVM_INSTALL_PREFIX}")
if(NOT CLANG_INSTALL_PREFIX STREQUAL LLVM_INSTALL_PREFIX)
   message(FATAL_ERROR "LLVM and Clang must come from one installation: ${LLVM_DIR} and ${Clang_DIR}")
endif()
if(NOT TARGET LLVM OR NOT TARGET clang-cpp OR NOT "WebAssembly" IN_LIST LLVM_TARGETS_TO_BUILD)
   message(FATAL_ERROR "CDT requires shared LLVM and clang-cpp libraries and the LLVM WebAssembly target")
endif()

set(CDT_LLVM_TOOLS
   clang clang++ llvm-ar llvm-ranlib llvm-nm llvm-objcopy llvm-objdump
   llvm-readobj llvm-readelf llvm-strip opt llc)
set(CDT_LLD_TOOLS lld ld.lld wasm-ld)
if(NOT CDT_LLD_BIN_DIR)
   set(CDT_LLD_BIN_DIR "${LLVM_TOOLS_BINARY_DIR}")
endif()

set(CDT_LLVM_TOOL_PATHS "")
foreach(tool IN LISTS CDT_LLVM_TOOLS CDT_LLD_TOOLS)
   if(tool IN_LIST CDT_LLD_TOOLS)
      set(tool_dir "${CDT_LLD_BIN_DIR}")
   else()
      set(tool_dir "${LLVM_TOOLS_BINARY_DIR}")
   endif()
   if(NOT EXISTS "${tool_dir}/${tool}")
      message(FATAL_ERROR "Missing LLVM tool ${tool_dir}/${tool}. Install the matching LLVM and LLD packages or set CDT_LLD_BIN_DIR.")
   endif()
   list(APPEND CDT_LLVM_TOOL_PATHS "${tool_dir}/${tool}")
endforeach()
list(APPEND CDT_LLVM_TOOLS ${CDT_LLD_TOOLS})

foreach(tool IN ITEMS "${LLVM_TOOLS_BINARY_DIR}/clang" "${CDT_LLD_BIN_DIR}/wasm-ld")
   execute_process(COMMAND "${tool}" --version OUTPUT_VARIABLE version_output
      ERROR_VARIABLE version_error RESULT_VARIABLE version_result)
   string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" tool_version "${version_output}")
   if(NOT version_result EQUAL 0 OR NOT tool_version VERSION_EQUAL LLVM_PACKAGE_VERSION)
      message(FATAL_ERROR "${tool} must run and report version ${LLVM_PACKAGE_VERSION}. ${version_output}${version_error}")
   endif()
endforeach()

execute_process(COMMAND "${LLVM_TOOLS_BINARY_DIR}/clang" -print-resource-dir
   OUTPUT_VARIABLE CDT_CLANG_RESOURCE_DIR OUTPUT_STRIP_TRAILING_WHITESPACE
   COMMAND_ERROR_IS_FATAL ANY)
if(NOT EXISTS "${CDT_CLANG_RESOURCE_DIR}/include/stddef.h")
   message(FATAL_ERROR "Clang resource headers are missing from ${CDT_CLANG_RESOURCE_DIR}")
endif()

message(STATUS "Using system LLVM ${LLVM_PACKAGE_VERSION} in ${LLVM_DIR}")
message(STATUS "Using Clang in ${Clang_DIR} and LLD in ${CDT_LLD_BIN_DIR}")
