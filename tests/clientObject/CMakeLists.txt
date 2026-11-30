# clientGame object class tests. Standalone:
#   cmake -S tests/clientObject -B build/clientObject -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/clientObject && ctest --test-dir build/clientObject --output-on-failure
# As part of the top-level build: add_subdirectory(src/client) (swg_client_game_object, swg_client_game_object_template) and add_subdirectory(tests/clientObject).
#
# ClientObjectTestSupport.h is a helper header that other test directories include.
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_client_game_object_template)
    message(FATAL_ERROR "tests/clientObject needs swg_client_game_object_template (add_subdirectory(src/client) first)")
endif()

get_filename_component(SWG_CO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

enable_testing()

# unit test: object class behaviour, no assets
add_executable(client_object_unit_test client_object_unit_test.cpp)
target_link_libraries(client_object_unit_test PRIVATE swg_client_game_object_template)
target_include_directories(client_object_unit_test PRIVATE ${SWG_CO_ROOT}/tests/foundation)
if(MSVC)
    target_compile_options(client_object_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME client_object_unit_test COMMAND client_object_unit_test)
set_tests_properties(client_object_unit_test PROPERTIES TIMEOUT 120)

# creatures / buildings: CreatureObject, PlayerObject, BuildingObject, CellObject and the client / remote creature controllers (no assets)
add_executable(creature_building_unit_test creature_building_unit_test.cpp)
target_link_libraries(creature_building_unit_test PRIVATE swg_client_game_object_template)
target_include_directories(creature_building_unit_test PRIVATE ${SWG_CO_ROOT}/tests/foundation)
if(MSVC)
    target_compile_options(creature_building_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
if(MSVC)
    target_link_options(creature_building_unit_test PRIVATE /MAP)
endif()
add_test(NAME creature_building_unit_test COMMAND creature_building_unit_test)
set_tests_properties(creature_building_unit_test PROPERTIES TIMEOUT 120)
