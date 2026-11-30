# Combat flow tests.  Every test name starts with "w17_02_" (ctest -R ^w17_02_).
#   w17_02_combat_flow_test   the combat flow from Core3's bytes through the real receivers (GameNetwork's Listener, the controllers, the production bindings) to the client's state:
#                             the attack command on the wire, CommandQueueRemove / Add, WeaponRanges, postures and their messages, CombatAction, CombatSpam into the chat window,
#                             ShowFlyText, UpdatePVPStatusMessage, the incapacitation countdown; hand-derived expectations, in-memory string tables (no client install needed)
# Part of the top-level build: add_subdirectory in tests/CMakeLists.txt (after the cuiGame/combat and cuiGame/hosts libraries exist).
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_W1702_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

foreach(dep swg_client_combat_flow_bindings swg_client_player_message_bindings swg_client_screen_hosts swg_client_ground_hud_bindings swg_client_game_game_network)
    if(NOT TARGET ${dep})
        message(STATUS "tests/w17_02: ${dep} not configured -- skipped")
        return()
    endif()
endforeach()

add_executable(w17_02_combat_flow_test w17_02_combat_flow_test.cpp)
target_link_libraries(w17_02_combat_flow_test PRIVATE
    swg_client_combat_flow_bindings swg_client_player_message_bindings swg_client_screen_hosts swg_client_ground_hud_bindings swg_client_cui_combat_install
    swg_client_game_game_network swg_client_game_core swg_client_game_object swg_client_game_object_template swg_client_combat_hud
    swg_shared_network_connection swg_shared_network_messages swg_shared_network swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics ws2_32)
target_include_directories(w17_02_combat_flow_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W1702_ROOT}/tests/foundation ${SWG_W1702_ROOT}/tests/common
    ${SWG_W1702_ROOT}/tests/clientGraphics)
target_compile_definitions(w17_02_combat_flow_test PRIVATE NOMINMAX)
target_compile_features(w17_02_combat_flow_test PRIVATE cxx_std_17)
add_test(NAME w17_02_combat_flow_test COMMAND w17_02_combat_flow_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w17_02_combat_flow_test PROPERTIES TIMEOUT 180)
if(MSVC)
    target_compile_options(w17_02_combat_flow_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /D_WINSOCK_DEPRECATED_NO_WARNINGS /utf-8)
endif()
