# travel and popup help tests; every test name starts with "w9_15_" (ctest regex)
#   w9_15_travel_unit_test    SwgCuiTicketPurchase / CuiPopupHelp / CuiPopupHelpData / SwgCuiTravelSetup on pages built from text and a synthetic travel table, scripted hosts;
#                             hand-derived expectations (no client install needed)
# As part of the top-level build: add_subdirectory(src/client/swgUserInterface/travel) and add_subdirectory(tests/swgCuiTravel).
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_W915_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(NOT TARGET swg_client_cui_travel)
    message(FATAL_ERROR "tests/swgCuiTravel needs swg_client_cui_travel (add_subdirectory(src/client/swgUserInterface/travel) first)")
endif()

set(SWG_W915_LIBS swg_client_cui_travel swg_client_game_object swg_client_game_object_template swg_client_ui_menu swg_client_ui_data swg_shared_utility swg_shared_file
    swg_shared_config swg_shared_diagnostics)
if(TARGET swg_client_cui_dialogs)
    list(APPEND SWG_W915_LIBS swg_client_cui_dialogs)
endif()
if(TARGET swg_client_game_commerce)
    list(APPEND SWG_W915_LIBS swg_client_game_commerce)
endif()

add_executable(w9_15_travel_unit_test w9_15_travel_unit_test.cpp)
target_link_libraries(w9_15_travel_unit_test PRIVATE ${SWG_W915_LIBS})
target_include_directories(w9_15_travel_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W915_ROOT}/tests/foundation)
add_test(NAME w9_15_travel_unit_test COMMAND w9_15_travel_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w9_15_travel_unit_test PROPERTIES TIMEOUT 180)
if(MSVC)
    target_compile_options(w9_15_travel_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
