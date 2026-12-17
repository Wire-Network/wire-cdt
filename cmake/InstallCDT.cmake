# PUBLIC ENTRY POINTS -- the tool names that get a /usr/bin symlink in the deb
# and the rpm (cmake/cpack-system-layout.cmake consumes this list via
# CPACK_WIRE_PUBLIC_ENTRY_POINTS). It is appended by the install macros below so
# there is ONE source of truth: the install rules themselves. Everything NOT in
# this list -- notably the bundled clang / clang++ / lld / ld.lld / opt / llc /
# wasm-ld / llvm-* binaries -- stays private to /usr/lib/cdt/bin and must never
# reach /usr/bin, where it would collide with the distro's own toolchain
# packages.
set(CDT_PUBLIC_ENTRY_POINTS "")
set(CDT_NATIVE_TOOL_PATHS "")

macro( cdt_tool_install_and_symlink file symlink )
   list(APPEND CDT_NATIVE_TOOL_PATHS "${CMAKE_BINARY_DIR}/tools/bin/${file}")
   if(NOT "${file}" STREQUAL "${symlink}")
      add_custom_command( TARGET CDTTools POST_BUILD
         COMMAND ${CMAKE_COMMAND} -E create_symlink ${file} ${CMAKE_BINARY_DIR}/bin/${symlink} )
   endif()
   install(FILES ${CMAKE_BINARY_DIR}/bin/${file}
      DESTINATION bin COMPONENT base
      PERMISSIONS OWNER_READ OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
   if(NOT "${file}" STREQUAL "${symlink}")
      install(CODE "execute_process(COMMAND \"${CMAKE_COMMAND}\" -E create_symlink \"${file}\" \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/bin/${symlink}\")" COMPONENT base)
   endif()
   # Both the real binary and its alias are public entry points.
   list(APPEND CDT_PUBLIC_ENTRY_POINTS "${file}" "${symlink}")
endmacro( cdt_tool_install_and_symlink )

macro( cdt_cmake_install_and_symlink file symlink )
   set(BINARY_DIR ${CMAKE_BINARY_DIR}/modules)
endmacro( cdt_cmake_install_and_symlink )

macro( cdt_libraries_install)
   execute_process(COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/lib)
   execute_process(COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/include)
   # Wasm sysroot archives -> base; native (host) testing archives -> dev.
   # lib/cmake is excluded: the packages ship the dedicated package-configured
   # variants installed from ${CMAKE_BINARY_DIR}/packaging (see CMakeLists.txt).
   install(DIRECTORY ${CMAKE_BINARY_DIR}/lib/ DESTINATION lib COMPONENT base
      PATTERN "libnative*" EXCLUDE
      PATTERN "cmake" EXCLUDE)
   # Guarded on the option, not merely on what happens to be sitting in lib/: a tree
   # reconfigured from native ON to OFF can still hold archives from the previous build.
   # stage_cdt_tree prunes those, and this makes packaging one impossible regardless.
   if(ENABLE_NATIVE_COMPILER)
      install(DIRECTORY ${CMAKE_BINARY_DIR}/lib/ DESTINATION lib COMPONENT dev
         FILES_MATCHING PATTERN "libnative*"
         PATTERN "cmake" EXCLUDE)
   endif()
   install(DIRECTORY ${CMAKE_BINARY_DIR}/include/ DESTINATION include COMPONENT base)
endmacro( cdt_libraries_install )

# Ensure bin/ exists before copying anything into it
add_custom_command( TARGET CDTTools POST_BUILD COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/bin )

foreach(tool IN LISTS CDT_LLVM_TOOLS)
   install(PROGRAMS "${CMAKE_BINARY_DIR}/bin/${tool}" DESTINATION bin COMPONENT base)
endforeach()

# CDT binutils aliases -- cdt-ar, cdt-ranlib, cdt-nm, ... each a SYMLINK onto its
# llvm-* counterpart in the same bin/.
#
# These MUST be installed, not merely created in the build tree:
# CDTWasmToolchain.cmake bakes CMAKE_AR=${CDT_ROOT}/bin/cdt-ar and
# CMAKE_RANLIB=${CDT_ROOT}/bin/cdt-ranlib, so every consumer that builds a STATIC
# library through the packaged toolchain invokes these paths. Without the install
# rule the packages shipped a toolchain file naming binaries the payload did not
# contain, and `add_library(... STATIC ...)` failed at the archive step with
# "Error running link command: No such file or directory". (The deleted
# scripts/generate_tarball.sh created these links by hand, so their absence was a
# payload regression, not a deliberate omission.)
#
# NOT public entry points -- deliberately absent from CDT_PUBLIC_ENTRY_POINTS, so
# they get NO /usr/bin symlink. The cdt- prefix means either choice is
# collision-free, so the tie is broken on consistency with what the list means:
# an entry point is a tool a HUMAN or a consuming build invokes BY NAME off PATH
# (cdt-cpp, cdt-protoc, cdt-pp). These are build-system plumbing addressed only
# by the ABSOLUTE ${CDT_ROOT}/bin/... path the toolchain file bakes, exactly like
# the llvm-ar / llvm-ranlib binaries they point at -- which are themselves
# private to the home. A /usr/bin/cdt-ar would therefore buy nothing and would
# widen the public surface the layout deliberately keeps minimal.
foreach(tool ranlib ar nm objcopy objdump readobj readelf strip)
   add_custom_command(TARGET CDTTools POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E create_symlink "llvm-${tool}" "${CMAKE_BINARY_DIR}/bin/cdt-${tool}" VERBATIM)
   # A RELATIVE symlink onto the sibling llvm-* binary: resolves identically in
   # the build tree, the cpack staging tree and after install, under any prefix.
   install(CODE "execute_process(COMMAND \"${CMAKE_COMMAND}\" -E create_symlink \"llvm-${tool}\" \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/bin/cdt-${tool}\")" COMPONENT base)
endforeach()

# CDT tools
foreach(tool pp wast2wasm wasm2wast)
  cdt_tool_install_and_symlink(sysio-${tool} cdt-${tool})
endforeach()

foreach(tool cdt-cc cdt-cpp cdt-ld cdt-abidiff cdt-init cdt-codegen cdt-protoc-gen-zpp)
  cdt_tool_install_and_symlink(${tool} ${tool})
endforeach()

# Install cdt-protoc (protoc from vcpkg, copied during tools build)
list(APPEND CDT_NATIVE_TOOL_PATHS "${CMAKE_BINARY_DIR}/tools/bin/cdt-protoc")
install(PROGRAMS ${CMAKE_BINARY_DIR}/bin/cdt-protoc
   DESTINATION bin COMPONENT base)
# cdt-protoc is installed directly rather than through the macro, so it registers
# itself as a public entry point here (wire-sysio's OPP model generation calls it).
list(APPEND CDT_PUBLIC_ENTRY_POINTS "cdt-protoc")

# Sysio plugins (built by tools project)
set(CDT_MODULE_PATHS "")
foreach(plugin sysio_attrs sysio_codegen)
   list(APPEND CDT_MODULE_PATHS "$<TARGET_FILE:${plugin}>")
   install(FILES "${CMAKE_BINARY_DIR}/bin/$<TARGET_FILE_NAME:${plugin}>"
      DESTINATION bin COMPONENT base
      PERMISSIONS OWNER_READ OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
endforeach()

if(APPLE)
   find_program(CDT_INSTALL_NAME_TOOL install_name_tool REQUIRED)
   find_program(CDT_OTOOL otool REQUIRED)
   find_program(CDT_CODESIGN codesign REQUIRED)
else()
   find_program(CDT_PATCHELF patchelf REQUIRED)
endif()

set(runtime_outputs "${CMAKE_BINARY_DIR}/lib/clang/${LLVM_VERSION_MAJOR}/include/stddef.h")
foreach(tool IN LISTS CDT_LLVM_TOOL_PATHS CDT_NATIVE_TOOL_PATHS)
   get_filename_component(name "${tool}" NAME)
   list(APPEND runtime_outputs "${CMAKE_BINARY_DIR}/bin/${name}")
endforeach()
foreach(plugin sysio_attrs sysio_codegen)
   # BYPRODUCTS cannot use target-dependent generator expressions.
   list(APPEND runtime_outputs "${CMAKE_BINARY_DIR}/bin/${plugin}${CMAKE_SHARED_LIBRARY_SUFFIX}")
endforeach()
set(runtime_stamp "${CMAKE_BINARY_DIR}/llvm-runtime.stamp")
set(runtime_script "${CMAKE_CURRENT_LIST_DIR}/StageLLVMRuntime.cmake")
add_custom_command(
   OUTPUT "${runtime_stamp}"
   BYPRODUCTS ${runtime_outputs}
   COMMAND ${CMAKE_COMMAND}
      "-DROOT=${CMAKE_BINARY_DIR}"
      "-DSTAMP=${runtime_stamp}"
      "-DLLVM_PREFIX=${LLVM_INSTALL_PREFIX}"
      "-DLLVM_LIBRARIES=$<TARGET_FILE:LLVM>;$<TARGET_FILE:clang-cpp>"
      "-DLLVM_VERSION=${LLVM_PACKAGE_VERSION}"
      "-DLLVM_VERSION_MAJOR=${LLVM_VERSION_MAJOR}"
      "-DCOMPILER_RESOURCE_DIR=${CDT_CLANG_RESOURCE_DIR}"
      "-DEXECUTABLES=${CDT_LLVM_TOOL_PATHS};${CDT_NATIVE_TOOL_PATHS}"
      "-DMODULES=${CDT_MODULE_PATHS}"
      "-DMULTIARCH=${CMAKE_LIBRARY_ARCHITECTURE}"
      "-DPATCHELF=${CDT_PATCHELF}"
      "-DINSTALL_NAME_TOOL=${CDT_INSTALL_NAME_TOOL}"
      "-DOTOOL=${CDT_OTOOL}"
      "-DCODESIGN=${CDT_CODESIGN}"
      -P "${runtime_script}"
   DEPENDS "${runtime_script}" "${CMAKE_CURRENT_LIST_FILE}"
      "${CDT_CLANG_RESOURCE_DIR}/include/stddef.h"
      $<TARGET_FILE:LLVM> $<TARGET_FILE:clang-cpp>
      ${CDT_LLVM_TOOL_PATHS} ${CDT_TOOLS_TARGETS}
   COMMENT "Preparing the private LLVM and CDT runtime"
   VERBATIM)
add_custom_target(cdt_llvm_runtime DEPENDS "${runtime_stamp}")
add_dependencies(CDTTools cdt_llvm_runtime)
set_property(DIRECTORY APPEND PROPERTY ADDITIONAL_CLEAN_FILES
   "${CMAKE_BINARY_DIR}/lib/llvm" "${CMAKE_BINARY_DIR}/lib/clang" "${CMAKE_BINARY_DIR}/licenses/llvm")

cdt_cmake_install_and_symlink(cdt-config.cmake cdt-config.cmake)
cdt_cmake_install_and_symlink(CDTWasmToolchain.cmake CDTWasmToolchain.cmake)
cdt_cmake_install_and_symlink(CDTMacros.cmake CDTMacros.cmake)

# Copy protobuf support files to main include dir for contract compilation
add_custom_command( TARGET CDTTools POST_BUILD
   COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/include
   COMMAND ${CMAKE_COMMAND} -E copy ${ZPP_BITS_INCLUDE_DIR}/zpp_bits.h ${CMAKE_BINARY_DIR}/include/
   COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/include/zpp
   COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_BINARY_DIR}/tools/include/zpp/zpp_options.proto ${CMAKE_BINARY_DIR}/include/zpp/
   COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/include/google/protobuf
   COMMAND ${CMAKE_COMMAND} -E copy ${ZPP_BITS_INCLUDE_DIR}/google/protobuf/descriptor.proto ${CMAKE_BINARY_DIR}/include/google/protobuf/ )
install(FILES ${CMAKE_BINARY_DIR}/tools/include/zpp/zpp_options.proto
   DESTINATION include/zpp COMPONENT base)
install(DIRECTORY ${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/include/google/protobuf
   DESTINATION include/google COMPONENT base)

# Install magic_enum headers
install(DIRECTORY ${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/include/magic_enum
   DESTINATION include COMPONENT base)

cdt_libraries_install()
