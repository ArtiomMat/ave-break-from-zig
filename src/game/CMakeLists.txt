file(GLOB_RECURSE GAME_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")

add_executable(game ${GAME_SOURCES})
target_link_libraries(game PRIVATE ave::ave ave::options)

target_precompile_headers(game REUSE_FROM ave)
