# Mirrors src/ave: ave/<dir>/foo.cpp  ->  ave/tests/<dir>/foo_test.cpp
file(GLOB_RECURSE AVE_UNIT_TESTS CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/*_test.cpp")

ave_add_test(ave_tests ${AVE_UNIT_TESTS})
