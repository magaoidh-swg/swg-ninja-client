# Tests of the swept collision tests (Intersect3d and its chain), the contacts (Contact3d) and the 24-bit precision of the shared
# collision leaf code.  One ctest regex selects them all:  ^w18_05_
#   w18_05_unit_test     geometric expectations worked out by hand, at 53 and 24 bits
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_collision_world swg_shared_collision_floor swg_shared_collision swg_shared_math)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "tests/w18_05 needs ${dep}")
    endif()
endforeach()

enable_testing()

add_executable(w18_05_unit_test w18_05_unit_test.cpp)
target_link_libraries(w18_05_unit_test PRIVATE swg_shared_collision_world)
if(MSVC)
    target_compile_options(w18_05_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w18_05_unit_test COMMAND w18_05_unit_test)
set_tests_properties(w18_05_unit_test PROPERTIES TIMEOUT 120)
