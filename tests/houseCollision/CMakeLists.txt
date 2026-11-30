# the collision of the statics inside a player house: the IsPlayerHouseHook of the client (0x4295d0) and its installation with SetupSharedCollision
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_client_game_core)
    message(STATUS "tests/houseCollision: swg_client_game_core not configured -- skipped")
    return()
endif()

get_filename_component(SWG_HC_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

add_executable(house_collision_unit_test house_collision_unit_test.cpp)
target_link_libraries(house_collision_unit_test PRIVATE swg_client_game_core swg_client_game_object swg_client_game_object_template)
target_include_directories(house_collision_unit_test PRIVATE ${SWG_HC_ROOT}/tests/foundation)
target_compile_definitions(house_collision_unit_test PRIVATE NOMINMAX)
if(MSVC)
    target_compile_options(house_collision_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME house_collision_unit_test COMMAND house_collision_unit_test)
set_tests_properties(house_collision_unit_test PROPERTIES TIMEOUT 120)
