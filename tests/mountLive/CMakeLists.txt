# Tests of the live mounts and vehicles (src/client/game/object: the mount / seat / rider transitions of CreatureObject, src/client/game/vehicle: the hover
# vehicle client dynamics and the terrain probes).  Part of the top-level build (add_subdirectory(tests/mountLive)).
#
#   mount_live_unit_test     asset free behaviour tests of the transitions: UpdateContainment puts creatures into a mount / ship seats through the real container classes
#   mount_live_vehicle_test  the hover vehicle dynamics and terrain probes over a terrain stub (no assets)
cmake_minimum_required(VERSION 3.16)
get_filename_component(SWG_ML_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_client_game_object_template OR NOT TARGET swg_shared_game_ship)
    message(STATUS "tests/mountLive: swg_client_game_object_template / swg_shared_game_ship not configured -- skipped")
    return()
endif()

enable_testing()

add_executable(mount_live_unit_test mount_live_unit_test.cpp)
target_link_libraries(mount_live_unit_test PRIVATE swg_client_game_object_template swg_shared_game_ship)
target_include_directories(mount_live_unit_test PRIVATE ${SWG_ML_ROOT}/tests/foundation)
target_compile_features(mount_live_unit_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(mount_live_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    target_link_options(mount_live_unit_test PRIVATE /MAP)
endif()
add_test(NAME mount_live_unit_test COMMAND mount_live_unit_test)
set_tests_properties(mount_live_unit_test PROPERTIES TIMEOUT 120)

# the hover vehicle physics: terrain probes and VehicleHoverDynamicsClient over a terrain stub (no assets)
if(TARGET swg_client_game_vehicle)
    add_executable(mount_live_vehicle_test mount_live_vehicle_test.cpp)
    target_link_libraries(mount_live_vehicle_test PRIVATE swg_client_game_vehicle swg_client_game_object_template swg_shared_game_ship)
    target_include_directories(mount_live_vehicle_test PRIVATE ${SWG_ML_ROOT}/tests/foundation)
    target_compile_features(mount_live_vehicle_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(mount_live_vehicle_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
        target_link_options(mount_live_vehicle_test PRIVATE /MAP)
    endif()
    add_test(NAME mount_live_vehicle_test COMMAND mount_live_vehicle_test)
    set_tests_properties(mount_live_vehicle_test PROPERTIES TIMEOUT 120)
endif()
