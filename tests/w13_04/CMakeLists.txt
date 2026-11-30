# Structure and harvester tests.  Every test name starts with "w13_04_" (ctest -R w13_04_).  Part of the top-level build:
# add_subdirectory(tests/w13_04) (after tests/w12_04).
#   w13_04_core3_wire_test    the harvester messages as the Core3 server writes them (HarvesterObjectMessage7 / InstallationObjectDeltaMessage7 / HarvesterResourceDataMessage /
#                             EmptyHopperCallback / ResourceHarvesterActivatePageMessage / PermissionListCreateMessage, encoders written from Core3's packet classes) through the
#                             ClientInstallationSynchronizedUi, CuiResourceManager and the message classes; the synchronized ui hook of the InstallationObject.  No install needed
get_filename_component(SWG_W13_04_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_client_swgcui_resource OR NOT TARGET swg_client_swgcui_structure)
    message(STATUS "tests/w13_04: swg_client_swgcui_resource / swg_client_swgcui_structure not configured -- skipped")
    return()
endif()

set(SWG_W13_04_INCLUDES ${SWG_W13_04_ROOT}/tests/swgCuiResource ${SWG_W13_04_ROOT}/tests/foundation ${SWG_W13_04_ROOT}/tests/common ${SWG_W13_04_ROOT}/tests/clientGraphics)
set(SWG_W13_04_LIBS swg_client_swgcui_resource swg_client_swgcui_structure swg_client_game_object swg_client_game_object_template swg_client_ui_menu swg_client_ui_data
    swg_shared_network_messages_world swg_shared_network_messages_commerce swg_shared_localization swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)

add_executable(w13_04_core3_wire_test w13_04_core3_wire_test.cpp)
target_link_libraries(w13_04_core3_wire_test PRIVATE ${SWG_W13_04_LIBS})
target_include_directories(w13_04_core3_wire_test PRIVATE ${SWG_W13_04_INCLUDES})
target_compile_definitions(w13_04_core3_wire_test PRIVATE NOMINMAX)
target_compile_features(w13_04_core3_wire_test PRIVATE cxx_std_17)
add_test(NAME w13_04_core3_wire_test COMMAND w13_04_core3_wire_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w13_04_core3_wire_test PROPERTIES TIMEOUT 180)
if(MSVC)
    target_compile_options(w13_04_core3_wire_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
