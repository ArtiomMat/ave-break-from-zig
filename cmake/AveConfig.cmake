include_guard(GLOBAL)

# ---------------------------------------------------------------------------
# Language
# ---------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_COLOR_DIAGNOSTICS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# ---------------------------------------------------------------------------
# Platform tag, used to locate src/vendor/lib/<tag>/
#   Linux -> linux-x86_64, Windows -> windows-x86_64, macOS -> darwin-aarch64
# ---------------------------------------------------------------------------
string(TOLOWER "${CMAKE_SYSTEM_NAME}" _ave_os)
string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" _ave_arch)
if(_ave_arch MATCHES "^(amd64|x86_64)$")
  set(_ave_arch x86_64)
elseif(_ave_arch MATCHES "^(arm64|aarch64)$")
  set(_ave_arch aarch64)
endif()
set(AVE_OS_TAG "${_ave_os}-${_ave_arch}" CACHE STRING "Platform tag for src/vendor/lib/<tag>")
set(AVE_VENDOR_DIR     "${PROJECT_SOURCE_DIR}/src/vendor")
set(AVE_VENDOR_LIB_DIR "${AVE_VENDOR_DIR}/lib/${AVE_OS_TAG}")
message(STATUS "Ave platform tag: ${AVE_OS_TAG}")

# ---------------------------------------------------------------------------
# Output directories
# ---------------------------------------------------------------------------
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/lib")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/lib")

# Executables look for shared libs next to themselves (copied there by ave_copy_runtime_libs).
if(UNIX)   # Linux and macOS
  set(CMAKE_BUILD_WITH_INSTALL_RPATH ON)
  if(APPLE)
    set(CMAKE_MACOSX_RPATH ON)
    set(CMAKE_INSTALL_RPATH "@loader_path")
  else()
    set(CMAKE_INSTALL_RPATH "$ORIGIN")
  endif()
endif()

# ---------------------------------------------------------------------------
# macOS + Homebrew: make keg-only formulae (openal-soft) and brew's pkg-config
# directory discoverable.
# ---------------------------------------------------------------------------
if(APPLE)
  # IDEs launched from the Dock often lack /opt/homebrew/bin on PATH, so add hints.
  find_program(AVE_BREW brew HINTS /opt/homebrew/bin /usr/local/bin)
  if(AVE_BREW)
    execute_process(COMMAND "${AVE_BREW}" --prefix
      OUTPUT_VARIABLE _ave_brew_prefix
      OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)

    set(_ave_pc_dirs "")
    if(IS_DIRECTORY "${_ave_brew_prefix}")
      list(APPEND CMAKE_PREFIX_PATH "${_ave_brew_prefix}")
      list(APPEND _ave_pc_dirs "${_ave_brew_prefix}/lib/pkgconfig")
    endif()

    # Keg-only formulae are not linked into the prefix, so ask brew where they live.
    foreach(_ave_formula IN ITEMS openal-soft)
      execute_process(COMMAND "${AVE_BREW}" --prefix "${_ave_formula}"
        OUTPUT_VARIABLE _ave_fprefix
        OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
      if(IS_DIRECTORY "${_ave_fprefix}")
        list(APPEND CMAKE_PREFIX_PATH "${_ave_fprefix}")
        list(APPEND _ave_pc_dirs "${_ave_fprefix}/lib/pkgconfig")
      endif()
    endforeach()

    if(_ave_pc_dirs)
      list(JOIN _ave_pc_dirs ":" _ave_pc_joined)
      if(NOT "$ENV{PKG_CONFIG_PATH}" STREQUAL "")
        string(APPEND _ave_pc_joined ":$ENV{PKG_CONFIG_PATH}")
      endif()
      set(ENV{PKG_CONFIG_PATH} "${_ave_pc_joined}")
    endif()
  endif()
endif()

# ---------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------
option(AVE_WARNINGS_AS_ERRORS "Treat warnings as errors"    OFF)
option(AVE_ASAN               "Build with AddressSanitizer" OFF)
option(AVE_NO_RTTI            "Disable RTTI"                ON)
option(AVE_NO_EXCEPTIONS      "Disable C++ exceptions"      ON)
option(AVE_OPENMP             "Link OpenMP"                 OFF)
set(AVE_MARCH "" CACHE STRING
    "-march value for GCC/Clang, e.g. x86-64-v3 or native (empty = compiler default). Ignored on MSVC.")

# ---------------------------------------------------------------------------
# Flags for our own code (link PRIVATE from ave/game)
# ---------------------------------------------------------------------------
add_library(ave_options INTERFACE)
add_library(ave::options ALIAS ave_options)

if(MSVC)   # cl.exe and clang-cl
  target_compile_options(ave_options INTERFACE /W4 /permissive- /Zc:__cplusplus /Zc:preprocessor /utf-8)

  # Strip the source root from __FILE__. Needs a native path with a trailing separator.
  file(TO_NATIVE_PATH "${CMAKE_SOURCE_DIR}" _ave_src_native)
  target_compile_options(ave_options INTERFACE "/d1trimfile:${_ave_src_native}\\")

  if(AVE_NO_RTTI)
    target_compile_options(ave_options INTERFACE /GR-)
  endif()
  if(AVE_NO_EXCEPTIONS)
    target_compile_options(ave_options INTERFACE /EHs-c-)
    target_compile_definitions(ave_options INTERFACE _HAS_EXCEPTIONS=0)
  endif()
  if(AVE_WARNINGS_AS_ERRORS)
    target_compile_options(ave_options INTERFACE /WX)
  endif()
  # /arch only knows SSE2/AVX/AVX2/AVX512, so AVE_MARCH is ignored here.
else()     # GCC, Clang (incl. Apple clang), MinGW
  target_compile_options(ave_options INTERFACE -Wall -Wextra -Wpedantic)
  target_compile_options(ave_options INTERFACE -fmacro-prefix-map=${CMAKE_SOURCE_DIR}/=)
  if(AVE_NO_RTTI)
    target_compile_options(ave_options INTERFACE -fno-rtti)
  endif()
  if(AVE_NO_EXCEPTIONS)
    target_compile_options(ave_options INTERFACE -fno-exceptions)
  endif()
  if(AVE_WARNINGS_AS_ERRORS)
    target_compile_options(ave_options INTERFACE -Werror)
  endif()
  if(AVE_MARCH)
    target_compile_options(ave_options INTERFACE -march=${AVE_MARCH})
  endif()

  # Debug hardening. Each standard library only honours its own macro.
  target_compile_definitions(ave_options INTERFACE
    $<$<CONFIG:Debug>:_GLIBCXX_ASSERTIONS>)
  if(APPLE)
    target_compile_definitions(ave_options INTERFACE
      $<$<CONFIG:Debug>:_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_DEBUG>)
  endif()
endif()

if(AVE_ASAN)
  if(MSVC)
    add_compile_options(/fsanitize=address)
  else()
    add_compile_options(-fsanitize=address -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address)
  endif()
  # A prebuilt system Abseil wouldn't be instrumented, so always build from source.
  set(FETCHCONTENT_TRY_FIND_PACKAGE_MODE NEVER)
endif()

if(AVE_OPENMP)
  find_package(OpenMP REQUIRED)
  target_link_libraries(ave_options INTERFACE OpenMP::OpenMP_CXX)
endif()

include(CheckIPOSupported)
check_ipo_supported(RESULT _ave_ipo_ok OUTPUT _ave_ipo_msg LANGUAGES C CXX)
if(_ave_ipo_ok)
  set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
endif()
