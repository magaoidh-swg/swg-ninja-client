# Tests of vehicles -- the hover vehicle dynamics (speeds, turn rate, acceleration of a ridden vehicle), the condition of a vehicle in the status window (hit points of a
# creature that is a vehicle), the vehicle destroyed / disabled and corpse name decorations.
# Every test name starts with "w25_04_" (ctest -R ^w25_04_).  Part of the top-level build: add_subdirectory in tests/CMakeLists.txt.
#   w25_04_vehicle_unit_test    VehicleHoverDynamics, CreatureObject::getRunSpeed / getWalkSpeed / getTurnRate / getAcceleration in every branch and
#                               TangibleObject::filterLocalizedName with hand derived expectations (no assets), and the bound name decoration over synthetic string tables
#   w25_04_status_test          a Core3 style vehicle baseline, the production describeTarget of the ground HUD and a real SwgCuiStatusGround page: a vehicle shows its hit points
get_filename_component(SWG_W25_04_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

# ---- the behaviour tests --------------------------------------------------------------------------------------------------------------------------------
if(TARGET swg_client_game_vehicle AND TARGET swg_client_game_object_template)
    add_executable(w25_04_vehicle_unit_test w25_04_vehicle_unit_test.cpp)
    target_link_libraries(w25_04_vehicle_unit_test PRIVATE swg_client_game_vehicle swg_client_game_object_template swg_shared_object_dynamics swg_shared_localization
                                                           swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w25_04_vehicle_unit_test PRIVATE ${SWG_W25_04_ROOT}/tests/foundation)
    target_compile_features(w25_04_vehicle_unit_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(w25_04_vehicle_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w25_04_vehicle_unit_test COMMAND w25_04_vehicle_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w25_04_vehicle_unit_test PROPERTIES TIMEOUT 180)
endif()

# ---- the status window ----------------------------------------------------------------------------------------------------------------------------------
if(TARGET swg_client_ground_hud_bindings AND TARGET swg_client_hud AND TARGET swg_client_game_object_template)
    add_executable(w25_04_status_test w25_04_status_test.cpp)
    target_link_libraries(w25_04_status_test PRIVATE swg_client_ground_hud_bindings swg_client_hud swg_client_game_object_template swg_shared_localization swg_shared_object
                                                     swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w25_04_status_test PRIVATE ${SWG_W25_04_ROOT}/tests/hudGroundChat ${SWG_W25_04_ROOT}/tests/cuiCore ${SWG_W25_04_ROOT}/tests/foundation)
    target_compile_features(w25_04_status_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(w25_04_status_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w25_04_status_test COMMAND w25_04_status_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w25_04_status_test PROPERTIES TIMEOUT 180)
endif()
