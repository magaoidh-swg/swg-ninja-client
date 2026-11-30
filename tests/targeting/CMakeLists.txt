# targeting and radial menu tests; every test name starts with "w11_04_" (ctest regex w11_04_)
#   w11_04_targeting_unit_test  the label / cursor table of the radial menu types, the object projection of the hover and target boxes with a
#                                 real Camera, the ObjectMenuRequest (0x146) sender against the request packer, the radial menu host over a scripted world (facts,
#                                 populateMenu, the defaultAction route -> performDefaultAction -> radial_menu.iff command -> the client command queue), the look-at flag
#                                 refresh and the action object lookup; hand-derived expectations
# As part of the top-level build: add_subdirectory(targeting) in tests/CMakeLists.txt (after screenHosts).
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_W1104_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(NOT TARGET swg_client_screen_hosts)
    message(FATAL_ERROR "tests/targeting needs swg_client_screen_hosts (add_subdirectory(src/client/cuiGame/hosts) first)")
endif()

set(SWG_W1104_LIBS swg_client_screen_hosts swg_client_swgcui_resource swg_client_game_object swg_client_game_object_template swg_client_ui_menu swg_client_ui_data
    swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)

add_executable(w11_04_targeting_unit_test w11_04_targeting_unit_test.cpp)
target_link_libraries(w11_04_targeting_unit_test PRIVATE ${SWG_W1104_LIBS})
target_include_directories(w11_04_targeting_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W1104_ROOT}/tests/foundation ${SWG_W1104_ROOT}/tests/common
    ${SWG_W1104_ROOT}/tests/clientGraphics ${SWG_W1104_ROOT}/tests/swgCuiResource)
target_compile_definitions(w11_04_targeting_unit_test PRIVATE NOMINMAX)
add_test(NAME w11_04_targeting_unit_test COMMAND w11_04_targeting_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w11_04_targeting_unit_test PROPERTIES TIMEOUT 180)
if(MSVC)
    target_compile_options(w11_04_targeting_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
