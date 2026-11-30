# Tests of the locations file and of the widget tooltips of the radar.  Every test name starts with "w18_03_"
# (ctest -R ^w18_03_).  Part of the top-level build: add_subdirectory in tests/CMakeLists.txt.
#   w18_03_unit_test     no client install: CuiLocationManager over synthetic locations.txt files (every line type, the include, the stop at an unknown type, the Warning), the
#                        UIWidget tooltip callback slot (+0xfc, GetLocalTooltipAt), the radar's default store of it, and the UIManager tooltip walk asking the callback
get_filename_component(SWG_W18_03_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_client_screen_hosts OR NOT TARGET swg_client_cui_widgets3d_bindings OR NOT TARGET swg_client_cui_combat_install OR NOT TARGET swg_client_cui_managers)
    message(STATUS "tests/w18_03: the screen host libraries are not configured -- skipped")
    return()
endif()

add_executable(w18_03_unit_test w18_03_unit_test.cpp)
target_link_libraries(w18_03_unit_test PRIVATE swg_client_cui_managers swg_client_radar swg_client_ui_menu swg_client_ui swg_shared_utility swg_shared_file swg_shared_config
    swg_shared_diagnostics)
target_include_directories(w18_03_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W18_03_ROOT}/tests/foundation)
target_compile_features(w18_03_unit_test PRIVATE cxx_std_17)
add_test(NAME w18_03_unit_test COMMAND w18_03_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w18_03_unit_test PROPERTIES TIMEOUT 120)

if(MSVC)
    target_compile_options(w18_03_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
