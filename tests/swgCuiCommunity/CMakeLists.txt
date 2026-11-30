# community window tests; every test name starts with "w9_08_" (ctest regex)
#   w9_08_community_unit_test    SwgCuiCommunity and its six pages, WhoManager, MatchMakingCharacterPreferenceId, the player callback bindings and the Hosts on pages built from
#                                text, synthetic tables and scripted hosts; hand-derived expectations (no client install needed)
# As part of the top-level build: add_subdirectory(src/client/swgUserInterface/community) and add_subdirectory(tests/swgCuiCommunity).
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_W908_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(NOT TARGET swg_client_cui_community)
    message(FATAL_ERROR "tests/swgCuiCommunity needs swg_client_cui_community (add_subdirectory(src/client/swgUserInterface/community) first)")
endif()

set(SWG_W908_LIBS swg_client_cui_community swg_client_game_object swg_client_game_object_template swg_client_ui_menu swg_client_ui_data swg_shared_utility swg_shared_file
    swg_shared_config swg_shared_diagnostics)
if(TARGET swg_client_cui_dialogs)
    list(APPEND SWG_W908_LIBS swg_client_cui_dialogs)
endif()
if(TARGET swg_client_game_commerce)
    list(APPEND SWG_W908_LIBS swg_client_game_commerce)
endif()
set(SWG_W908_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W908_ROOT}/tests/foundation ${SWG_W908_ROOT}/tests/gameData ${SWG_W908_ROOT}/tests/datatable
    ${SWG_W908_ROOT}/tests/communityManagers ${SWG_W908_ROOT}/tests/cuiNetworkManagers)

add_executable(w9_08_community_unit_test w9_08_community_unit_test.cpp)
target_link_libraries(w9_08_community_unit_test PRIVATE ${SWG_W908_LIBS})
target_include_directories(w9_08_community_unit_test PRIVATE ${SWG_W908_INCLUDES})
add_test(NAME w9_08_community_unit_test COMMAND w9_08_community_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w9_08_community_unit_test PROPERTIES TIMEOUT 180)
if(MSVC)
    target_compile_options(w9_08_community_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
