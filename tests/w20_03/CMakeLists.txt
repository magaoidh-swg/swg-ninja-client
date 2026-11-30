# Tests (the PlayerObject profile functions: biography / badge requests, role play and match making flags, title, spoken language, quests, draft
# schematics, experience; the CreatureObject forwards and the host bindings).  Every test name starts with "w20_03_" (ctest -R ^w20_03_).  Part of
# the test build: tests/CMakeLists.txt add_subdirectory.
#   w20_03_player_profile_test   hand-derived behaviour of the PlayerObject members over a creature with a real "ghost" slot container
#   w20_03_biography_flow_test   the biography of a player end to end: the editBiography action, Core3's Biography packet through the controller, the editor
#   w20_03_hosts_test            the production hosts (character sheet, community window, chat, overlay, match making, prose variable, datapad quest hooks) over a scripted
#                                world whose player creature holds a PlayerObject: the commands reach the server through the real ClientCommandQueue
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_player swg_client_game_object swg_client_game_object_template swg_client_game_command)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "tests/w20_03 needs ${dep}")
    endif()
endforeach()

get_filename_component(SWG_W2003_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

function(swg_w2003_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE ${ARGN})
    target_include_directories(${name} PRIVATE ${SWG_W2003_ROOT}/tests/foundation)
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endfunction()

swg_w2003_test(w20_03_player_profile_test swg_client_game_player swg_client_game_object swg_client_game_object_template swg_client_game_command)
add_test(NAME w20_03_player_profile_test COMMAND w20_03_player_profile_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w20_03_player_profile_test PROPERTIES TIMEOUT 120)

# the biography of a player end to end: the editBiography action, Core3's Biography packet through the controller, the editor
if(TARGET swg_client_player_message_bindings AND TARGET swg_client_creation_player_bindings AND TARGET swg_client_swgcui_creation)
    add_executable(w20_03_biography_flow_test w20_03_biography_flow_test.cpp)
    target_link_libraries(w20_03_biography_flow_test PRIVATE swg_client_player_message_bindings swg_client_creation_player_bindings swg_client_swgcui_creation swg_client_game_player
        swg_client_game_object swg_client_game_object_template swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w20_03_biography_flow_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W2003_ROOT}/tests/foundation ${SWG_W2003_ROOT}/tests/hudGroundChat)
    target_compile_definitions(w20_03_biography_flow_test PRIVATE NOMINMAX)
    add_test(NAME w20_03_biography_flow_test COMMAND w20_03_biography_flow_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w20_03_biography_flow_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(w20_03_biography_flow_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()

# the production hosts over a scripted world
if(TARGET swg_client_screen_hosts AND TARGET swg_client_swgcui_resource AND TARGET swg_client_ui_menu AND TARGET swg_client_ui_data)
    add_executable(w20_03_hosts_test w20_03_hosts_test.cpp)
    if(TARGET swg_client_creation_player_bindings)
        target_link_libraries(w20_03_hosts_test PRIVATE swg_client_creation_player_bindings)
    endif()
    target_link_libraries(w20_03_hosts_test PRIVATE swg_client_screen_hosts swg_client_swgcui_resource swg_client_game_object swg_client_game_object_template swg_client_ui_menu
        swg_client_ui_data swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w20_03_hosts_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W2003_ROOT}/tests/foundation ${SWG_W2003_ROOT}/tests/common
        ${SWG_W2003_ROOT}/tests/clientGraphics ${SWG_W2003_ROOT}/tests/swgCuiResource)
    target_compile_definitions(w20_03_hosts_test PRIVATE NOMINMAX)
    add_test(NAME w20_03_hosts_test COMMAND w20_03_hosts_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w20_03_hosts_test PROPERTIES TIMEOUT 180)
    if(MSVC)
        target_compile_options(w20_03_hosts_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
