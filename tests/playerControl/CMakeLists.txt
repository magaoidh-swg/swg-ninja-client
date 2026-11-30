# player control tests (PlayerCreatureController, CommandCppFuncs, the command queue network link, the camera binding, the audio adapter).
# Standalone use is not supported: the targets come from the top-level build (add_subdirectory(src/client) and src/client/game/player first).
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_client_game_player)
    message(FATAL_ERROR "tests/playerControl needs swg_client_game_player (add_subdirectory(src/client/game/player) first)")
endif()

get_filename_component(SWG_PC_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

enable_testing()

add_executable(player_control_unit_test player_control_unit_test.cpp)
target_link_libraries(player_control_unit_test PRIVATE swg_client_game_player swg_client_game_object_template)
target_include_directories(player_control_unit_test PRIVATE ${SWG_PC_ROOT}/tests/foundation)
if(MSVC)
    target_compile_options(player_control_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME player_control_unit_test COMMAND player_control_unit_test)
set_tests_properties(player_control_unit_test PROPERTIES TIMEOUT 120)
