# survey, sampling and harvester tests; every test name starts with "w9_11_" (ctest regex)
#   w9_11_resource_unit_test    CuiSurveyManager / CuiResourceManager / SwgCuiSurvey / the harvester pages and their table models on pages built from text, scripted hosts and a real
#                               InstallationObject with its synchronized ui; hand-derived expectations
# ResourceTestSupport.h is also used by tests of other directories.
# As part of the top-level build: add_subdirectory(src/client/swgUserInterface/resource) and add_subdirectory(tests/swgCuiResource).
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_W911_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(NOT TARGET swg_client_swgcui_resource)
    message(FATAL_ERROR "tests/swgCuiResource needs swg_client_swgcui_resource (add_subdirectory(src/client/swgUserInterface/resource) first)")
endif()

set(SWG_W911_LIBS swg_client_swgcui_resource swg_client_game_object swg_client_game_object_template swg_client_ui_menu swg_client_ui_data swg_shared_utility swg_shared_file
    swg_shared_config swg_shared_diagnostics)

add_executable(w9_11_resource_unit_test w9_11_resource_unit_test.cpp)
target_link_libraries(w9_11_resource_unit_test PRIVATE ${SWG_W911_LIBS})
target_include_directories(w9_11_resource_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W911_ROOT}/tests/foundation ${SWG_W911_ROOT}/tests/common ${SWG_W911_ROOT}/tests/clientGraphics)
add_test(NAME w9_11_resource_unit_test COMMAND w9_11_resource_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w9_11_resource_unit_test PROPERTIES TIMEOUT 180)
if(MSVC)
    target_compile_options(w9_11_resource_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
