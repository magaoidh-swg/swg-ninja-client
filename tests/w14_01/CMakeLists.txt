# Crafting session tests (the server messages, the production crafting host and the draft schematic text builders).  Every test name starts with "w14_01_"
# (ctest -R w14_01_).  Part of the top-level build: add_subdirectory(tests/w14_01) (after tests/w12_04).
#   w14_01_crafting_session_test   a fake server sends the crafting controller messages (0x102 / 0x103 / 0x10c / 0x113 / 0x1be / 0x1c2) as wire bytes through the controller hook into the real
#                                  CuiCraftManager (draft select -> assembly -> experimentation -> customization -> prototype -> end), the two forwarded page notifications, the text of the slot /
#                                  option / attribute descriptions and the resource match rating with in-memory string tables, and the production CraftingHost without UNIMPLEMENTED reports (no install)
get_filename_component(SWG_W14_01_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_client_screen_hosts)
    message(STATUS "tests/w14_01: swg_client_screen_hosts not configured -- skipped")
    return()
endif()

set(SWG_W14_01_LIBS swg_client_screen_hosts swg_client_crafting swg_client_crafting_result swg_client_inventory swg_client_game_object swg_client_game_object_template
    swg_client_game_manufacture swg_shared_object swg_shared_localization swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)

add_executable(w14_01_crafting_session_test w14_01_crafting_session_test.cpp)
target_link_libraries(w14_01_crafting_session_test PRIVATE ${SWG_W14_01_LIBS})
target_include_directories(w14_01_crafting_session_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W14_01_ROOT}/tests/foundation ${SWG_W14_01_ROOT}/tests/inventory
    ${SWG_W14_01_ROOT}/tests/crafting ${SWG_W14_01_ROOT}/tests/w9_10)
target_compile_definitions(w14_01_crafting_session_test PRIVATE NOMINMAX)
target_compile_features(w14_01_crafting_session_test PRIVATE cxx_std_17)
add_test(NAME w14_01_crafting_session_test COMMAND w14_01_crafting_session_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w14_01_crafting_session_test PROPERTIES TIMEOUT 180)
if(MSVC)
    target_compile_options(w14_01_crafting_session_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
