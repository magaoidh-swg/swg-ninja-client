# Mount tests: SaddleManager, RiderSpineTransformModifier, WanderController and the client building / ship / weapon object templates.
# Part of the top-level build (add_subdirectory(tests/mount)).
#
#   mount_unit_test      behaviour on synthetic tables and objects (no client install needed): the entry classes, the loaders and lookups, the Fatal texts, the mount side with fake
#                        hardpoint objects, RiderSpineTransformModifier, WanderController, ClientObjectTerrainModificationNotification
get_filename_component(SWG_MOUNT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_client_game_mount OR NOT TARGET swg_client_game_object_template)
    message(STATUS "tests/mount: swg_client_game_mount not configured -- skipped")
    return()
endif()

add_executable(mount_unit_test mount_unit_test.cpp)
target_link_libraries(mount_unit_test PRIVATE swg_client_game_mount swg_client_game_object_template swg_shared_diagnostics)
target_include_directories(mount_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(mount_unit_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(mount_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME mount_unit_test COMMAND mount_unit_test)
set_tests_properties(mount_unit_test PROPERTIES TIMEOUT 300)
