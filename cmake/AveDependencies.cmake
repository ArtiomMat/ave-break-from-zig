include_guard(GLOBAL)

# ---------------------------------------------------------------------------
# Vendored headers: anything dropped in src/vendor/include is available
# project-wide, as a SYSTEM include (no warnings from third-party code).
# ---------------------------------------------------------------------------
add_library(ave_vendor_headers INTERFACE)
add_library(ave::vendor_headers ALIAS ave_vendor_headers)
target_include_directories(ave_vendor_headers SYSTEM INTERFACE
                           "${AVE_VENDOR_DIR}/include")

# ---------------------------------------------------------------------------
# Abseil (absl::flat_hash_map & friends), fetched at configure time.
# FIND_PACKAGE_ARGS makes FetchContent try a system Abseil first and only
# download if find_package(absl CONFIG) fails.
# ---------------------------------------------------------------------------
include(FetchContent)

set(ABSL_PROPAGATE_CXX_STD ON  CACHE BOOL "" FORCE)  # inherit our CMAKE_CXX_STANDARD
set(ABSL_BUILD_TESTING     OFF CACHE BOOL "" FORCE)  # no gtest / absl tests
set(ABSL_ENABLE_INSTALL    OFF CACHE BOOL "" FORCE)  # don't pollute our install rules
set(BUILD_TESTING          OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    abseil
    URL      https://github.com/abseil/abseil-cpp/archive/refs/tags/20260526.0.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SYSTEM
    EXCLUDE_FROM_ALL
    FIND_PACKAGE_ARGS NAMES absl CONFIG
)
FetchContent_MakeAvailable(abseil)

if(TARGET absl::flat_hash_map)
  message(STATUS "  absl::flat_hash_map: available")
endif()

# ---------------------------------------------------------------------------
# GoogleTest (gtest + gmock), only when building tests.
# Same pattern as Abseil: system package first, download if not found.
# Provides GTest::gtest, GTest::gtest_main, GTest::gmock, GTest::gmock_main.
# ---------------------------------------------------------------------------
option(AVE_BUILD_TESTS "Build unit tests (fetches GoogleTest if not installed)" ON)

if(AVE_BUILD_TESTS)
  set(INSTALL_GTEST          OFF CACHE BOOL "" FORCE)  # don't pollute our install rules
  set(BUILD_GMOCK            ON  CACHE BOOL "" FORCE)
  set(gtest_force_shared_crt ON  CACHE BOOL "" FORCE)  # MSVC: match our /MD runtime

  FetchContent_Declare(
      googletest
      URL      https://github.com/google/googletest/releases/download/v1.17.0/googletest-1.17.0.tar.gz
      URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
      DOWNLOAD_EXTRACT_TIMESTAMP TRUE
      SYSTEM
      EXCLUDE_FROM_ALL
      FIND_PACKAGE_ARGS NAMES GTest CONFIG
  )
  FetchContent_MakeAvailable(googletest)

  if(TARGET GTest::gtest_main)
    message(STATUS "  GTest::gtest_main: available")
  else()
    message(FATAL_ERROR "AVE_BUILD_TESTS is ON but GoogleTest could not be resolved")
  endif()

  include(GoogleTest)   # gtest_discover_tests()
  enable_testing()
  #
  #   # -------------------------------------------------------------------------
  #   # ave::test_deps: everything a test executable needs (gtest, gmock, main).
  #   # -------------------------------------------------------------------------
  #   add_library(ave_test_deps INTERFACE)
  #   add_library(ave::test_deps ALIAS ave_test_deps)
  #   target_link_libraries(ave_test_deps INTERFACE
  #                         GTest::gtest_main GTest::gmock
  #                         absl::flat_hash_map)   # tests see the same deps as the engine
  #
  #   # -------------------------------------------------------------------------
  #   # ave_add_test(<name> SOURCES <files...> [LIBS <targets...>])
  #   #
  #   # Builds a test executable linked against ave::test_deps (+ LIBS), and
  #   # registers each TEST()/TEST_F() with CTest via gtest_discover_tests.
  #   #   ave_add_test(ave_core_tests SOURCES core/test_math.cpp LIBS ave_core)
  #   # -------------------------------------------------------------------------
  #   function(ave_add_test name)
  #     cmake_parse_arguments(PARSE_ARGV 1 ARG "" "" "SOURCES;LIBS")
  #     if(NOT ARG_SOURCES)
  #       message(FATAL_ERROR "ave_add_test(${name}): SOURCES is required")
  #     endif()
  #     add_executable(${name} ${ARG_SOURCES})
  #     target_link_libraries(${name} PRIVATE ave::test_deps ${ARG_LIBS})
  #     gtest_discover_tests(${name} DISCOVERY_MODE PRE_TEST)  # don't run exe at build time
  #     set_target_properties(${name} PROPERTIES FOLDER "tests")
  #   endfunction()
endif()

# ---------------------------------------------------------------------------
# ave_use_library(<Target::name> [CONFIG <pkg>] [PKGCONFIG <module>] [LIB <names...>])
#
# Resolution order:
#   1. vendored binary in src/vendor/lib/<os-tag>/   (explicit project choice wins)
#   2. CMake config package                           (find_package CONFIG)
#   3. pkg-config module
# Never fatal; the caller checks the targets afterwards.
# ---------------------------------------------------------------------------
function(ave_use_library target)
  cmake_parse_arguments(PARSE_ARGV 1 ARG "" "CONFIG;PKGCONFIG" "LIB")
  if(TARGET ${target})
    return()
  endif()
  string(MAKE_C_IDENTIFIER "${target}" id)

  if(ARG_LIB)
    unset(AVE_VENDORED_${id} CACHE)     # re-scan every configure
    find_library(AVE_VENDORED_${id}
            NAMES ${ARG_LIB}
            PATHS "${AVE_VENDOR_LIB_DIR}"
            NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)   # don't re-root under a cross sysroot
    if(AVE_VENDORED_${id})
      add_library(${target} UNKNOWN IMPORTED)
      set_target_properties(${target} PROPERTIES IMPORTED_LOCATION "${AVE_VENDORED_${id}}")
      target_link_libraries(${target} INTERFACE ave_vendor_headers)
      message(STATUS "  ${target}: vendored (${AVE_VENDORED_${id}})")
      return()
    endif()
  endif()

  if(ARG_CONFIG)
    find_package(${ARG_CONFIG} CONFIG QUIET)
    if(TARGET ${target})
      message(STATUS "  ${target}: system (CMake config)")
      return()
    endif()
  endif()

  if(ARG_PKGCONFIG)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
      pkg_check_modules(AVE_PC_${id} QUIET IMPORTED_TARGET ${ARG_PKGCONFIG})
      if(TARGET PkgConfig::AVE_PC_${id})
        add_library(${target} INTERFACE IMPORTED)
        target_link_libraries(${target} INTERFACE PkgConfig::AVE_PC_${id})
        message(STATUS "  ${target}: system (pkg-config)")
        return()
      endif()
    endif()
  endif()
endfunction()

# ---------------------------------------------------------------------------
# Engine dependencies
# ---------------------------------------------------------------------------
message(STATUS "Resolving dependencies (vendored dir: ${AVE_VENDOR_LIB_DIR})")

ave_use_library(SDL3::SDL3     CONFIG SDL3   PKGCONFIG sdl3    LIB SDL3)
ave_use_library(Opus::opus     CONFIG Opus   PKGCONFIG opus    LIB opus)
ave_use_library(Ogg::ogg       CONFIG Ogg    PKGCONFIG ogg     LIB ogg)
ave_use_library(OpenAL::OpenAL CONFIG OpenAL PKGCONFIG openal  LIB OpenAL32 openal soft_oal)
ave_use_library(WebP::webp     CONFIG WebP   PKGCONFIG libwebp LIB webp libwebp)
ave_use_library(Lua::Lua                     PKGCONFIG lua5.4  LIB lua lua54 lua5.4)

# Lua: last resort is CMake's FindLua module, which gives variables, not a target.
if(NOT TARGET Lua::Lua)
  find_package(Lua QUIET)
  if(LUA_FOUND OR Lua_FOUND)
    add_library(Lua::Lua INTERFACE IMPORTED)
    set_target_properties(Lua::Lua PROPERTIES
            INTERFACE_INCLUDE_DIRECTORIES "${LUA_INCLUDE_DIR}"
            INTERFACE_LINK_LIBRARIES      "${LUA_LIBRARIES}")
    message(STATUS "  Lua::Lua: system (FindLua)")
  endif()
endif()

set(_ave_required SDL3::SDL3 Opus::opus Ogg::ogg OpenAL::OpenAL WebP::webp Lua::Lua
                  absl::flat_hash_map)
set(_ave_missing "")
foreach(_t IN LISTS _ave_required)
  if(NOT TARGET ${_t})
    list(APPEND _ave_missing ${_t})
  endif()
endforeach()
if(_ave_missing)
  message(FATAL_ERROR
        "Missing dependencies: ${_ave_missing}\n"
        "Install them system-wide, or place the binaries in ${AVE_VENDOR_LIB_DIR}")
endif()

# ---------------------------------------------------------------------------
# Vulkan (via Vulkan Loader; future-proof for macOS + KosmicKrisp ICD)
#
# On macOS, we link against the Vulkan Loader (libvulkan.dylib from Homebrew
# or the LunarG SDK), NOT directly against a driver/ICD. At runtime, the
# loader selects KosmicKrisp via its ICD manifest (VK_DRIVER_FILES).
# ---------------------------------------------------------------------------
option(AVE_REQUIRE_VULKAN "Fail configuration if Vulkan is missing" ON)
option(AVE_VULKAN_USE_VOLK "Use vendored volk meta-loader instead of linking libvulkan directly" OFF)

# Try to find system Vulkan SDK / headers + loader
find_package(Vulkan QUIET)

# Create an umbrella interface target so engine code just links `ave::vulkan`
add_library(ave_vulkan INTERFACE)
add_library(ave::vulkan ALIAS ave_vulkan)

if(Vulkan_FOUND OR TARGET Vulkan::Headers)
  if(AVE_NO_EXCEPTIONS)
    target_compile_definitions(ave_options INTERFACE
      VULKAN_HPP_NO_EXCEPTIONS
    )
  endif()

  if(AVE_VULKAN_USE_VOLK)
    # Using volk: only need Vulkan headers, no direct link to vulkan-1 / libvulkan
    if(TARGET Vulkan::Headers)
      target_link_libraries(ave_vulkan INTERFACE Vulkan::Headers)
    else()
      target_include_directories(ave_vulkan SYSTEM INTERFACE ${Vulkan_INCLUDE_DIRS})
    endif()
    target_compile_definitions(ave_vulkan INTERFACE AVE_VULKAN_USE_VOLK=1)
    message(STATUS "  ave::vulkan: headers only (volk meta-loader enabled)")
  else()
    target_link_libraries(ave_vulkan INTERFACE Vulkan::Vulkan)
    message(STATUS "  ave::vulkan: Vulkan::Vulkan (${Vulkan_LIBRARIES})")
  endif()

  target_compile_definitions(ave_vulkan INTERFACE
    AVE_HAS_VULKAN=1
    VK_NO_PROTOTYPES=$<BOOL:${AVE_VULKAN_USE_VOLK}>
  )

  # -------------------------------------------------------------------------
  # macOS / KosmicKrisp future-proofing
  # -------------------------------------------------------------------------
  if(APPLE)
    # KosmicKrisp runs via Vulkan Portability / Metal underneath.
    # Define a platform flag so renderer init can safely request
    # VK_KHR_portability_enumeration if the loader reports it.
    target_compile_definitions(ave_vulkan INTERFACE AVE_VULKAN_APPLE=1)
    message(STATUS "  ave::vulkan (macOS): configured for Vulkan Loader / KosmicKrisp ICD")
  endif()
elseif(AVE_REQUIRE_VULKAN)
  message(FATAL_ERROR
    "Vulkan not found.\n"
    "  - Windows/Linux: install the Vulkan SDK or libvulkan-dev.\n"
    "  - macOS (KosmicKrisp): install vulkan-headers & vulkan-loader (Homebrew or LunarG SDK) "
    "and ensure the KosmicKrisp ICD JSON is visible via VK_DRIVER_FILES at runtime.")
else()
  message(STATUS "  ave::vulkan: not found (building without Vulkan)")
endif()
