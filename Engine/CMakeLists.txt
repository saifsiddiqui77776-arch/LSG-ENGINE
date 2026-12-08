cmake_minimum_required(VERSION 3.22)
project(LSGEngineHost LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(LSG_BUILD_TESTS "Build unit tests" ON)
option(LSG_BUILD_BENCHMARKS "Build the LSGCoreBench micro-benchmarks" ON)

if(LSG_BUILD_TESTS)
  enable_testing()
  include(FetchContent)
  FetchContent_Declare(googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)
endif()

add_subdirectory(Source/Runtime/Core)
