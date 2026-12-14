cmake_minimum_required(VERSION 3.16)
project(ricardian_incremental LANGUAGES CXX)

find_package(cdt REQUIRED)
add_subdirectory(contract)
target_ricardian_directory(hello "${CMAKE_CURRENT_SOURCE_DIR}")
