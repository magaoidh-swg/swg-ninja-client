# the door open / close effects: the PlayEffectHook of the client (ClientEffectManager::playClientEffect 0x523020) and its installation with SetupSharedCollision
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_client_game_core)
    message(STATUS "tests/doorEffect: swg_client_game_core not configured -- skipped")
    return()
endif()

get_filename_component(SWG_DE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

add_executable(door_effect_unit_test door_effect_unit_test.cpp)
target_link_libraries(door_effect_unit_test PRIVATE swg_client_game_core swg_client_game_effect)
target_include_directories(door_effect_unit_test PRIVATE ${SWG_DE_ROOT}/tests/foundation)
target_compile_definitions(door_effect_unit_test PRIVATE NOMINMAX)
if(MSVC)
    target_compile_options(door_effect_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME door_effect_unit_test COMMAND door_effect_unit_test)
set_tests_properties(door_effect_unit_test PROPERTIES TIMEOUT 120)
