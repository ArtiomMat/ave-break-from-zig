file(GLOB_RECURSE AVE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")

# Test sources live under tests/ and must never be compiled into the library.
file(GLOB_RECURSE AVE_TEST_SOURCES CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp")
list(REMOVE_ITEM AVE_SOURCES ${AVE_TEST_SOURCES})

add_library(ave STATIC ${AVE_SOURCES})
add_library(ave::ave ALIAS ave)

# <ave/...> and <game/...> resolve from src/
target_include_directories(ave PUBLIC "${PROJECT_SOURCE_DIR}/src")

target_precompile_headers(ave PUBLIC
  <vulkan/vulkan_raii.hpp>
  <format> <vector> <string> <span> <algorithm> <memory>
)

target_link_libraries(ave
  PUBLIC
    ave::vendor_headers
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

if(TARGET wgpu::native)
  target_link_libraries(ave PUBLIC wgpu::native)
endif()

# ---------------------------------------------------------------------------
# Unit tests
# ---------------------------------------------------------------------------
if(AVE_BUILD_TESTS)
  add_executable(test_ave ${AVE_TEST_SOURCES})
  target_link_libraries(test_ave
    PRIVATE
      ave::ave
      ave::options
      GTest::gtest_main
      GTest::gmock
  )

  gtest_discover_tests(test_ave DISCOVERY_MODE PRE_TEST)
endif()
