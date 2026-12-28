cmake_minimum_required(VERSION 3.21)
project(ChapelCast VERSION 0.4.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(CHAPELCAST_BUILD_APP "Build the ChapelCast Qt application" ON)
option(CHAPELCAST_BUILD_VCAM "Build the ChapelCast Camera DirectShow filter (Windows)" ON)
option(CHAPELCAST_BUILD_TESTS "Build unit tests" ON)

if(CHAPELCAST_BUILD_TESTS)
  enable_testing()
endif()

add_subdirectory(core)

if(CHAPELCAST_BUILD_VCAM)
  add_subdirectory(vcam)
endif()

if(CHAPELCAST_BUILD_APP)
  add_subdirectory(app)
endif()

if(CHAPELCAST_BUILD_TESTS)
  add_executable(core_tests tests/core_tests.cpp)
  target_link_libraries(core_tests PRIVATE chapelcast_core)
  add_test(NAME core_tests COMMAND core_tests)
endif()
