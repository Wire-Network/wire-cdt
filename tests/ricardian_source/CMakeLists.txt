cmake_minimum_required(VERSION 3.16)
project(hello)
find_package(cdt REQUIRED)

set(header "${CMAKE_CURRENT_SOURCE_DIR}/hello.hpp")
set_property(SOURCE hello.cpp APPEND PROPERTY OBJECT_DEPENDS "${header}")
add_contract(hello hello hello.cpp)
target_include_directories(hello PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")

get_property(dependencies SOURCE hello.cpp PROPERTY OBJECT_DEPENDS)
if(NOT header IN_LIST dependencies)
   message(FATAL_ERROR "add_contract discarded the existing dependency on ${header}")
endif()
