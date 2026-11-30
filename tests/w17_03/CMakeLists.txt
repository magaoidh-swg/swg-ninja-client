# Tests (crafting and resources connected end to end).  Every test name starts with "w17_03_" (ctest -R ^w17_03_).
# Part of the test build: tests/CMakeLists.txt add_subdirectory.
#   w17_03_flow_test          the links of the crafting / resource flow through the real dispatchers with the bytes the Core3 server writes: the command table functions split /
#                             survey / getSample (bound), the radial SPLIT of a resource container, the HUD "getSample" route, Core3's survey messages, a whole Core3
#                             crafting session (PLAY 9, the crafting controller messages, MSCO 3 / 6 / 7 baselines and deltas, the outgoing 0x107 / 0x106 / 0x15a parsed the way
#                             Core3 parses them), a Core3 resource container
# W1703Support.h is also used by other test directories (tests/w18_02 and the tests that build on it).
get_filename_component(SWG_W17_03_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_client_screen_hosts OR NOT TARGET swg_client_swgcui_resource)
    message(STATUS "tests/w17_03: swg_client_screen_hosts / swg_client_swgcui_resource not configured -- skipped")
    return()
endif()

set(SWG_W17_03_LIBS swg_client_screen_hosts swg_client_swgcui_resource swg_client_toolbar swg_client_cui_settings swg_client_cui_managers swg_client_crafting
    swg_client_game_player swg_client_game_command swg_client_game_structure swg_client_game_manufacture swg_client_game_object swg_client_game_object_template
    swg_shared_network_messages swg_shared_network_messages_commerce swg_client_ui_menu swg_client_ui_data
    swg_shared_localization swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
set(SWG_W17_03_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W17_03_ROOT}/tests/foundation ${SWG_W17_03_ROOT}/tests/common ${SWG_W17_03_ROOT}/tests/clientGraphics
    ${SWG_W17_03_ROOT}/tests/swgCuiResource)

add_executable(w17_03_flow_test w17_03_flow_test.cpp)
target_link_libraries(w17_03_flow_test PRIVATE ${SWG_W17_03_LIBS})
target_include_directories(w17_03_flow_test PRIVATE ${SWG_W17_03_INCLUDES})
target_compile_definitions(w17_03_flow_test PRIVATE NOMINMAX)
target_compile_features(w17_03_flow_test PRIVATE cxx_std_17)
add_test(NAME w17_03_flow_test COMMAND w17_03_flow_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w17_03_flow_test PROPERTIES TIMEOUT 180)

if(MSVC)
    target_compile_options(w17_03_flow_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
