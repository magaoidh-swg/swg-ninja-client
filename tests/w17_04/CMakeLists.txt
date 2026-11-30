# Tests of missions, groups, mail and waypoints, connected end to end.  Every test name starts with "w17_04_" (ctest -R ^w17_04_).  Part of the top-level build:
# add_subdirectory in tests/CMakeLists.txt.
#   w17_04_wire_test          no assets: the client's mail, mission and waypoint bytes parsed with the Core3 callbacks' parse sequence, Core3's mail bytes decoded by the client messages, the
#                             production confirmation / datapad / group services without a UI tree
get_filename_component(SWG_W17_04_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_client_screen_hosts)
    message(STATUS "tests/w17_04: swg_client_screen_hosts not configured -- skipped")
    return()
endif()

set(SWG_W17_04_LIBS swg_client_screen_hosts swg_client_ground_hud_bindings swg_client_cui_combat_install swg_client_game_object swg_client_game_object_template
    swg_client_skeletal_appearance swg_shared_localization swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics swg_shared_network_messages swg_shared_network)

add_executable(w17_04_wire_test w17_04_wire_test.cpp)
target_link_libraries(w17_04_wire_test PRIVATE ${SWG_W17_04_LIBS})
target_include_directories(w17_04_wire_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W17_04_ROOT}/tests/foundation)
target_compile_definitions(w17_04_wire_test PRIVATE NOMINMAX)
target_compile_features(w17_04_wire_test PRIVATE cxx_std_17)
add_test(NAME w17_04_wire_test COMMAND w17_04_wire_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w17_04_wire_test PROPERTIES TIMEOUT 180)

if(MSVC)
    target_compile_options(w17_04_wire_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
