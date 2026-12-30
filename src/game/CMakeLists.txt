file(GLOB_RECURSE GAME_SOURCES CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/*.cc"
     "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
     "${CMAKE_CURRENT_SOURCE_DIR}/*.cxx")

add_executable(game ${GAME_SOURCES})
target_link_libraries(game PRIVATE ave::ave ave::options)

# Reuse ave's precompiled header. The flags match because both use ave::options.
target_precompile_headers(game REUSE_FROM ave)

# Prebuilt shared libraries must sit next to the executable at run time.
ave_copy_runtime_libs(game)
