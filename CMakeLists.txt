cmake_minimum_required(VERSION 3.25)

# These must be decided before project(), because the compiler is set up from them.
if(APPLE)
  # std::format in libc++ needs macOS 13.3+. Override with -DCMAKE_OSX_DEPLOYMENT_TARGET=...
  if(NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "14.0")
  endif()
endif()
option(AVE_MACOS_UNIVERSAL "Build arm64 + x86_64 binaries on macOS (vendored libs must be universal too)" OFF)
if(APPLE AND AVE_MACOS_UNIVERSAL)
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64")
endif()

project(Ave VERSION 0.1.0 LANGUAGES C CXX)

if(PROJECT_SOURCE_DIR STREQUAL PROJECT_BINARY_DIR)
  message(FATAL_ERROR
    "In-source builds are not supported. Use: cmake -S . -B build/<name>  (or cmake --preset <name>)")
endif()

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")

include(AveConfig)
include(AveDependencies)

add_subdirectory(src/ave)
add_subdirectory(src/game)

option(AVE_BUILD_TESTS "Build unit tests" ${PROJECT_IS_TOP_LEVEL})
if(AVE_BUILD_TESTS)
  enable_testing()
  include(AveTesting)
  add_subdirectory(src/ave/tests)
endif()
