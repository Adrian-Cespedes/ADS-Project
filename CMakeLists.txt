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
