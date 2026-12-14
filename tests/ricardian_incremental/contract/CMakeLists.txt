add_contract(hello hello include/hello.hpp)
# Add the ABI-producing source after target creation, before its parent registers the clause.
target_sources(hello PRIVATE hello.cpp)
target_include_directories(hello PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
