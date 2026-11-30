# Tests of the space radar and group windows (the space radar, the space group window, the fly out page, the launch invitation, the formation window and the comm
# window).  Every test name starts with "w23_03_" (ctest -R ^w23_03_).  Part of the test build: tests/CMakeLists.txt add_subdirectory.
#   w23_03_unit_test     hand derived expectations on synthetic pages (no game installation): the radar arithmetic and the blip drawing, the planar radar, the depth buffer, the launch invitation
#                        replayed with controller messages, ...
#   w23_03_ship_test     the parts of the radars and of the fly out page that read real ShipObjects
#   w23_03_group_test    the windows that read the player's group over a real world of objects
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_W2303_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(NOT TARGET swg_client_space_radar_group)
    message(FATAL_ERROR "tests/w23_03 needs swg_client_space_radar_group (add_subdirectory(src/client/swgUserInterface/space/radarGroup) first)")
endif()

set(SWG_W2303_LIBS swg_client_space_radar_group swg_client_game_object swg_client_game_object_template swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)

add_executable(w23_03_unit_test w23_03_unit_test.cpp w23_03_blip_tests.cpp w23_03_launch_tests.cpp w23_03_planar_tests.cpp w23_03_spherical_tests.cpp
               w23_03_flyout_tests.cpp w23_03_formation_tests.cpp w23_03_conversation_tests.cpp w23_03_setup_tests.cpp w23_03_radar_tests.cpp)
target_link_libraries(w23_03_unit_test PRIVATE ${SWG_W2303_LIBS} swg_client_ui_menu swg_client_ui_data swg_client_toolbar)
target_include_directories(w23_03_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W2303_ROOT}/tests/foundation)
target_compile_definitions(w23_03_unit_test PRIVATE NOMINMAX)
add_test(NAME w23_03_unit_test COMMAND w23_03_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w23_03_unit_test PROPERTIES TIMEOUT 300)
if(MSVC)
    target_compile_options(w23_03_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

# real ShipObjects (ClientShipObjectTemplate::createObject): the gauges and arcs of the radars, the conversion for the piloted ship and the blip drawing.  The access of ShipObject.h is opened for
# this translation unit (the values the server's baselines carry are set directly).
add_executable(w23_03_ship_test w23_03_ship_test.cpp)
target_link_libraries(w23_03_ship_test PRIVATE ${SWG_W2303_LIBS} swg_client_ui_menu swg_client_ui_data swg_client_toolbar swg_shared_autodelta)
target_include_directories(w23_03_ship_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W2303_ROOT}/tests/foundation)
target_compile_definitions(w23_03_ship_test PRIVATE NOMINMAX)
add_test(NAME w23_03_ship_test COMMAND w23_03_ship_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w23_03_ship_test PROPERTIES TIMEOUT 300)
if(MSVC)
    target_compile_options(w23_03_ship_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

# the windows that read the player's group over a real world of objects: a player CreatureObject in a NetworkScene, a GroupObject made from a baseline package, ShipObjects.
add_executable(w23_03_group_test w23_03_group_test.cpp)
target_link_libraries(w23_03_group_test PRIVATE ${SWG_W2303_LIBS} swg_client_ui_menu swg_client_ui_data swg_client_toolbar swg_shared_autodelta swg_shared_network_messages ws2_32)
target_include_directories(w23_03_group_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W2303_ROOT}/tests/foundation ${SWG_W2303_ROOT}/tests/w17_03 ${SWG_W2303_ROOT}/tests/common
                           ${SWG_W2303_ROOT}/tests/clientGraphics ${SWG_W2303_ROOT}/tests/groundHud)
target_link_options(w23_03_group_test PRIVATE /DEBUG)   # a pdb in Release: CrashTrace names the function of an access violation
target_compile_definitions(w23_03_group_test PRIVATE NOMINMAX)
add_test(NAME w23_03_group_test COMMAND w23_03_group_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w23_03_group_test PROPERTIES TIMEOUT 300)
if(MSVC)
    target_compile_options(w23_03_group_test PRIVATE /W4 /wd4458 /wd4121 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
