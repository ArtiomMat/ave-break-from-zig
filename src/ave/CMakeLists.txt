# Engine library.
#  - Sources are globbed. CONFIGURE_DEPENDS re-checks on every build, so new files
#    are picked up without re-running cmake by hand.
#  - Third-party source under src/vendor/src (e.g. volk.c, vk_mem_alloc.cpp) goes into
#    its own static target, `ave_vendor`. It gets no PCH and no engine warnings.
#    Prebuilt binaries belong in src/vendor/lib/<tag> instead.

file(GLOB_RECURSE AVE_ALL_SOURCES CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/*.c"
     "${CMAKE_CURRENT_SOURCE_DIR}/*.cc"
     "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
     "${CMAKE_CURRENT_SOURCE_DIR}/*.cxx")

# Test sources live under tests/ and must never be compiled into the library.
file(GLOB_RECURSE AVE_TEST_SOURCES CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/tests/*")

set(AVE_SOURCES ${AVE_ALL_SOURCES})
if(AVE_TEST_SOURCES)
  list(REMOVE_ITEM AVE_SOURCES ${AVE_TEST_SOURCES})
endif()

# C files can't use the C++ precompiled header, so they opt out.
set(AVE_C_SOURCES "")
foreach(_src IN LISTS AVE_SOURCES)
  if(_src MATCHES "\\.c$")
    list(APPEND AVE_C_SOURCES "${_src}")
  endif()
endforeach()
if(AVE_C_SOURCES)
  set_source_files_properties(${AVE_C_SOURCES} PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
endif()

add_library(ave STATIC ${AVE_SOURCES})
add_library(ave::ave ALIAS ave)

# <ave/...> and <game/...> resolve from src/
target_include_directories(ave PUBLIC "${PROJECT_SOURCE_DIR}/src")

# C++ headers. Note: target_precompile_headers only applies these to C++ sources,
# because the C sources above opted out.
target_precompile_headers(ave PUBLIC
  <format> <vector> <string> <span> <algorithm> <memory>)

target_link_libraries(ave
  PUBLIC
    ave::vendor_headers
    ave::vulkan
    SDL3::SDL3
    Lua::Lua
    absl::flat_hash_map
  PRIVATE
    ave::options
    Opus::opus
    Ogg::ogg
    OpenAL::OpenAL
    WebP::webp
)

# ---------------------------------------------------------------------------
# Vendored source (volk, VMA, ...). Own target, no PCH, warnings silenced.
# It is linked PRIVATE to ave. Static libraries propagate that as link-only,
# so the game still gets the symbols.
# ---------------------------------------------------------------------------
file(GLOB_RECURSE AVE_VENDOR_SOURCES CONFIGURE_DEPENDS
     "${AVE_VENDOR_DIR}/src/*.c"
     "${AVE_VENDOR_DIR}/src/*.cc"
     "${AVE_VENDOR_DIR}/src/*.cpp")
if(AVE_VENDOR_SOURCES)
  add_library(ave_vendor STATIC ${AVE_VENDOR_SOURCES})
  if(MSVC)
    target_compile_options(ave_vendor PRIVATE /w)
  else()
    target_compile_options(ave_vendor PRIVATE -w)
  endif()
  target_link_libraries(ave_vendor PRIVATE ave::vendor_headers ave::vulkan)
  target_link_libraries(ave PRIVATE ave_vendor)
endif()
