# Tests of the collision code for oriented shapes (MultiShape oriented bounds, point / ray / closest point / shape pair tests against yawed and oriented boxes and
# oriented cylinders).  One ctest regex selects them all:  ^w16_05_
#   w16_05_unit_test     geometric expectations worked out independently of the code under test
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_collision_world swg_shared_collision_floor swg_shared_collision swg_shared_math)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "tests/w16_05 needs ${dep}")
    endif()
endforeach()

enable_testing()

add_executable(w16_05_unit_test w16_05_unit_test.cpp)
target_link_libraries(w16_05_unit_test PRIVATE swg_shared_collision_world)
if(MSVC)
    target_compile_options(w16_05_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w16_05_unit_test COMMAND w16_05_unit_test)
set_tests_properties(w16_05_unit_test PROPERTIES TIMEOUT 120)
