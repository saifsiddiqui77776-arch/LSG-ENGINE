cmake_minimum_required(VERSION 3.22)
project(LSGEngineHost LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(LSG_BUILD_TESTS "Build unit tests" ON)
option(LSG_BUILD_BENCHMARKS "Build the LSGCoreBench micro-benchmarks" ON)
option(LSG_ENABLE_ASAN "Instrument host code and tests with AddressSanitizer/LeakSanitizer" OFF)
if(LSG_ENABLE_ASAN)
  if(ANDROID OR NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    message(FATAL_ERROR "LSG_ENABLE_ASAN requires a GCC or Clang host build")
  endif()
  add_compile_options(-fsanitize=address -fno-omit-frame-pointer -g)
  add_link_options(-fsanitize=address)
endif()

if(LSG_BUILD_TESTS)
  enable_testing()
  include(FetchContent)
  FetchContent_Declare(googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)
endif()

add_subdirectory(Source/Runtime/Platform)
add_subdirectory(Source/Runtime/Core)
