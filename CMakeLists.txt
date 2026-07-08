cmake_minimum_required(VERSION 3.16)
project(rindex CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_compile_options(-O2 -DNDEBUG -Wall)

# Header-only SDSL fork (xxsds) vendored under vendor/.
include_directories(
  ${CMAKE_SOURCE_DIR}/include
  ${CMAKE_SOURCE_DIR}/vendor/sdsl-lite/include
)

add_executable(rindex
  src/main.cpp
)

# --- Unit tests -------------------------------------------------------------
enable_testing()

add_executable(rindex_tests
  tests/test_main.cpp
  tests/test_rlbwt.cpp
  tests/test_count.cpp
  tests/test_locate.cpp
  tests/test_approx.cpp
  tests/test_suffix_tree.cpp
  tests/test_edge.cpp
)
target_include_directories(rindex_tests PRIVATE ${CMAKE_SOURCE_DIR}/tests)

# One CTest entry per category (filters the test binary by name substring).
add_test(NAME rlbwt       COMMAND rindex_tests rlbwt_)
add_test(NAME count       COMMAND rindex_tests count_)
add_test(NAME locate      COMMAND rindex_tests locate_)
add_test(NAME approx      COMMAND rindex_tests approx_)
add_test(NAME suffix_tree COMMAND rindex_tests cst_)
add_test(NAME edge        COMMAND rindex_tests edge_)
