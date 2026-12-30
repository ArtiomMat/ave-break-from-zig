include_guard(GLOBAL)

# ---------------------------------------------------------------------------
# Vendored headers: anything dropped in src/vendor/include is available
# project-wide, as a SYSTEM include (no warnings from third-party code).
# ---------------------------------------------------------------------------
add_library(ave_vendor_headers INTERFACE)
add_library(ave::vendor_headers ALIAS ave_vendor_headers)
target_include_directories(ave_vendor_headers SYSTEM INTERFACE "${AVE_VENDOR_DIR}/include")

# ---------------------------------------------------------------------------
# Abseil (absl::flat_hash_map & friends), fetched at configure time.
# FIND_PACKAGE_ARGS makes FetchContent try a system Abseil first and only
# download if find_package(absl CONFIG) fails.
#
# Plain variables, not FORCE'd cache entries. CMP0077 (NEW, via our
# cmake_minimum_required) makes the subproject's option() honour them, and
# later dependencies (Catch2, etc.) don't get their cache settings overwritten.
# ---------------------------------------------------------------------------
include(FetchContent)

set(ABSL_PROPAGATE_CXX_STD ON)   # inherit our CMAKE_CXX_STANDARD
set(ABSL_BUILD_TESTING     OFF)  # no absl tests
set(ABSL_ENABLE_INSTALL    OFF)  # don't pollute our install rules

FetchContent_Declare(
    abseil
    URL      https://github.com/abseil/abseil-cpp/archive/refs/tags/20260526.0.tar.gz
    # URL_HASH SHA256=<pin this once verified>   # supply-chain integrity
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
      target_link_libraries(${target} INTERFACE ave::vendor_headers)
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
# Homebrew's Lua formula may not ship lua5.4.pc, so the FindLua fallback below covers that case.
ave_use_library(Lua::Lua                     PKGCONFIG lua5.4  LIB lua lua54 lua5.4)

# Last resort: CMake's FindLua module gives variables, not a target.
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
# Vulkan (via the Vulkan Loader; future-proof for macOS + KosmicKrisp ICD)
#
# On macOS we link the Vulkan Loader (libvulkan.dylib from Homebrew or the LunarG SDK),
# NOT a driver/ICD. At runtime the loader selects KosmicKrisp via its ICD manifest.
# ---------------------------------------------------------------------------
option(AVE_REQUIRE_VULKAN "Fail configuration if Vulkan is missing" ON)
option(AVE_VULKAN_USE_VOLK "Use vendored volk meta-loader instead of linking libvulkan directly" OFF)

find_package(Vulkan QUIET)

# Umbrella interface target: engine code links `ave::vulkan`.
add_library(ave_vulkan INTERFACE)
add_library(ave::vulkan ALIAS ave_vulkan)

if(Vulkan_FOUND OR TARGET Vulkan::Headers)
  if(AVE_NO_EXCEPTIONS)
    target_compile_definitions(ave_options INTERFACE VULKAN_HPP_NO_EXCEPTIONS)
  endif()

  if(AVE_VULKAN_USE_VOLK)
    # volk resolves entry points itself. The header checks VK_NO_PROTOTYPES with
    # #if defined, so it must be a bare define: VK_NO_PROTOTYPES=0 still counts.
    target_link_libraries(ave_vulkan INTERFACE Vulkan::Headers)
    target_compile_definitions(ave_vulkan INTERFACE AVE_VULKAN_USE_VOLK=1 VK_NO_PROTOTYPES)
    message(STATUS "  ave::vulkan: headers only (volk meta-loader enabled)")
  else()
    target_link_libraries(ave_vulkan INTERFACE Vulkan::Vulkan)
    message(STATUS "  ave::vulkan: Vulkan::Vulkan (${Vulkan_LIBRARIES})")
  endif()

  target_compile_definitions(ave_vulkan INTERFACE AVE_HAS_VULKAN=1)

  if(APPLE)
    # If we ever want MoltenVK this is useful. The flag lets renderer init
    # request VK_KHR_portability_enumeration when the loader reports it.
    target_compile_definitions(ave_vulkan INTERFACE AVE_VULKAN_APPLE=1)
    message(STATUS "  ave::vulkan (macOS): configured for Vulkan Loader / MoltenVK ICD")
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

# ---------------------------------------------------------------------------
# Runtime libraries: prebuilt shared libs in src/vendor/lib/<tag>/ must sit next to
# the executable, because the loader can't find them there otherwise. ave_copy_runtime_libs()
# copies them into the executable's output folder after each build.
# ---------------------------------------------------------------------------
if(WIN32)
  file(GLOB AVE_VENDORED_RUNTIME_LIBS CONFIGURE_DEPENDS "${AVE_VENDOR_LIB_DIR}/*.dll")
elseif(APPLE)
  file(GLOB AVE_VENDORED_RUNTIME_LIBS CONFIGURE_DEPENDS "${AVE_VENDOR_LIB_DIR}/*.dylib")
else()
  file(GLOB AVE_VENDORED_RUNTIME_LIBS CONFIGURE_DEPENDS
       "${AVE_VENDOR_LIB_DIR}/*.so"
       "${AVE_VENDOR_LIB_DIR}/*.so.*")
endif()

function(ave_copy_runtime_libs target)
  if(NOT AVE_VENDORED_RUNTIME_LIBS)
    return()
  endif()
  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            ${AVE_VENDORED_RUNTIME_LIBS}
            "$<TARGET_FILE_DIR:${target}>"
    VERBATIM)
endfunction()
