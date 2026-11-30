# Tests of terrain, water, flora and environment.  Every test name starts with "w20_04_" (ctest -R "^w20_04_").  Part of the top-level build: add_subdirectory in
# tests/CMakeLists.txt.
#   w20_04_unit_test         hand worked scenarios for the water environment map (GroundEnvironment::updateWaterEnvironmentMap) and the blend shader expiry of TerrainShaderManager
#   w20_04_water_volume_test GameMusicManager::computeWaterVolume over the PRODUCTION world (GameMusicBindings, a real TerrainObject over a stub appearance)
get_filename_component(SWG_W2004_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
foreach(dep swg_client_game_core swg_client_music swg_client_environment swg_client_terrain_wiring swg_client_audio swg_shared_terrain_appearance)
    if(NOT TARGET ${dep})
        message(STATUS "tests/w20_04: ${dep} not configured -- skipped")
        return()
    endif()
endforeach()

set(SWG_W2004_LIBS swg_client_game_core swg_client_music swg_client_environment swg_client_terrain_wiring swg_client_audio swg_client_game_object swg_client_game_object_template
    swg_client_game_command swg_client_game_ship swg_shared_utility swg_shared_file swg_shared_config swg_shared_object swg_shared_terrain_appearance swg_shared_diagnostics
    swg_shared_math swg_shared_foundation)

# ---- hand worked scenarios -------------------------------------------------------------------------------------------------------------------------------------------------
add_executable(w20_04_unit_test w20_04_unit_test.cpp)
target_link_libraries(w20_04_unit_test PRIVATE swg_client_environment swg_client_terrain_wiring swg_shared_math swg_shared_foundation)
target_include_directories(w20_04_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W2004_ROOT}/tests/foundation)
target_compile_definitions(w20_04_unit_test PRIVATE NOMINMAX)
target_compile_features(w20_04_unit_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(w20_04_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w20_04_unit_test COMMAND w20_04_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w20_04_unit_test PROPERTIES TIMEOUT 300)

# ---- computeWaterVolume over the production world --------------------------------------------------------------------------------------------------------------------------
add_executable(w20_04_water_volume_test w20_04_water_volume_test.cpp)
target_link_libraries(w20_04_water_volume_test PRIVATE ${SWG_W2004_LIBS})
target_include_directories(w20_04_water_volume_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W2004_ROOT}/tests/foundation)
target_compile_definitions(w20_04_water_volume_test PRIVATE NOMINMAX)
target_compile_features(w20_04_water_volume_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(w20_04_water_volume_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w20_04_water_volume_test COMMAND w20_04_water_volume_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w20_04_water_volume_test PROPERTIES TIMEOUT 300)
