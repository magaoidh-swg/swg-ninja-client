# Ground radar tests: CuiWidgetGroundRadar, SwgCuiGroundRadar, BlipPane, WaypointPane.
#   ground_radar_unit_test   behaviour with hand-derived expectations (no client install needed)
# As part of the top-level build: add_subdirectory(tests/groundRadar).  Select all with: ctest -R ground_radar
get_filename_component(SWG_GROUND_RADAR_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(TARGET swg_client_radar)
    add_executable(ground_radar_unit_test ground_radar_unit_test.cpp)
    target_link_libraries(ground_radar_unit_test PRIVATE swg_client_radar swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(ground_radar_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_GROUND_RADAR_ROOT}/tests/foundation ${SWG_GROUND_RADAR_ROOT}/tests/cuiCore)
    add_test(NAME ground_radar_unit_test COMMAND ground_radar_unit_test)
    set_tests_properties(ground_radar_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(ground_radar_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
