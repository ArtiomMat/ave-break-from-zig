include_guard(GLOBAL)
include(FetchContent)
include(GoogleTest)

# Always built from source: a system gtest won't match our RTTI/exception/ASan flags.
set(INSTALL_GTEST OFF)
set(BUILD_GMOCK   OFF)            # flip ON if you want gMock
set(gtest_force_shared_crt ON)    # match our /MD(d) CRT on MSVC

FetchContent_Declare(
    googletest
    URL      https://github.com/google/googletest/archive/refs/tags/v1.18.0.tar.gz
    URL_HASH SHA256=6e3191c1455468b3fc35a417fb565c1c5071aee1b7e7f85e30cf48a98d37d8b5
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SYSTEM
    EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(googletest)

# gtest's CMake force-enables exceptions on its own targets. These options land
# later on the command line, so they win.
foreach(_t IN ITEMS gtest gtest_main)
  if(MSVC)
    if(AVE_NO_RTTI)
      target_compile_options(${_t} PRIVATE /GR-)
    endif()
    if(AVE_NO_EXCEPTIONS)
      target_compile_options(${_t} PRIVATE /EHs-c- /D_HAS_EXCEPTIONS=0)
    endif()
  else()
    if(AVE_NO_RTTI)
      target_compile_options(${_t} PRIVATE -fno-rtti)
    endif()
    if(AVE_NO_EXCEPTIONS)
      target_compile_options(${_t} PRIVATE -fno-exceptions)
    endif()
  endif()
endforeach()

# ave_add_test(<name> <sources...>)
function(ave_add_test name)
  add_executable(${name} ${ARGN})
  target_link_libraries(${name} PRIVATE ave::options GTest::gtest_main)
  if(TARGET ave)
    target_link_libraries(${name} PRIVATE ave)
  endif()
  ave_copy_runtime_libs(${name})   # before discovery, so shared libs are in place
  gtest_discover_tests(${name} DISCOVERY_MODE PRE_TEST)
endfunction()
