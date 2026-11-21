cmake_minimum_required(VERSION 3.25)
project(Ave VERSION 0.1.0 LANGUAGES C CXX)

if(PROJECT_SOURCE_DIR STREQUAL PROJECT_BINARY_DIR)
    message(FATAL_ERROR "In-source builds are not supported. Use: cmake --preset <name>")
endif()

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")

include(AveConfig)
include(AveDependencies)

add_subdirectory(src/ave)
add_subdirectory(src/game)
