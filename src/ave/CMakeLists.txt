file(GLOB_RECURSE AVE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")

add_library(ave STATIC ${AVE_SOURCES})
add_library(ave::ave ALIAS ave)

# <ave/...> and <game/...> resolve from src/
target_include_directories(ave PUBLIC "${PROJECT_SOURCE_DIR}/src")

target_link_libraries(ave
    PUBLIC
        ave::vendor_headers
        SDL3::SDL3
        Lua::Lua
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
