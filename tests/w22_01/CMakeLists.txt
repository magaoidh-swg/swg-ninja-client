# Memory tests: Game's memory limit collection, the MemoryManager counters and the reference counts of MeshGeneratorTemplate.  One ctest regex selects them all:  ^w22_01_
#   w22_01_memory_unit_test     the counting operator new / delete (block sizes worked out by hand), MemoryManager limit / report, ClientMemoryLimit, the GameMemoryLimit
#                               arithmetic, the debug heap checks finding a damaged block and a write after free (Debug builds)
#   w22_01_template_race_test   MeshGeneratorTemplate reference counts while a second thread pins templates through the asynchronous loader's fetch function
#   w22_01_collect_test         Game::garbageCollect with the real counter, limit, flag and collectors (the terrain array pools freed, the pools still installed)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_memory swg_shared_memory_operator_new swg_client_memory_limit swg_client_skeletal_mesh swg_client_game_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "tests/w22_01 needs ${dep}")
    endif()
endforeach()

get_filename_component(SWG_W2201_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

enable_testing()

# ---- the unit test (the counting operator new is linked: its objects replace the CRT's operators in this executable) ----
add_executable(w22_01_memory_unit_test w22_01_memory_unit_test.cpp)
target_link_libraries(w22_01_memory_unit_test PRIVATE swg_shared_memory swg_shared_memory_operator_new swg_client_memory_limit swg_shared_foundation)
target_include_directories(w22_01_memory_unit_test PRIVATE ${SWG_W2201_ROOT}/src/client/game/core)   # GameMemoryLimit.h (header only)
if(MSVC)
    target_compile_options(w22_01_memory_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w22_01_memory_unit_test COMMAND w22_01_memory_unit_test)
set_tests_properties(w22_01_memory_unit_test PROPERTIES TIMEOUT 120)

# ---- the reference count race of MeshGeneratorTemplate (the list's own code, two threads) ----
add_executable(w22_01_template_race_test w22_01_template_race_test.cpp)
target_link_libraries(w22_01_template_race_test PRIVATE swg_client_skeletal_mesh)
if(MSVC)
    target_compile_options(w22_01_template_race_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w22_01_template_race_test COMMAND w22_01_template_race_test)
set_tests_properties(w22_01_template_race_test PROPERTIES TIMEOUT 300)

# ---- Game::garbageCollect with the real collectors and the real counter ----
add_executable(w22_01_collect_test w22_01_collect_test.cpp)
target_link_libraries(w22_01_collect_test PRIVATE swg_client_game_core swg_shared_memory_operator_new)
target_compile_definitions(w22_01_collect_test PRIVATE NOMINMAX)
if(MSVC)
    target_compile_options(w22_01_collect_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w22_01_collect_test COMMAND w22_01_collect_test)
set_tests_properties(w22_01_collect_test PROPERTIES TIMEOUT 120)
