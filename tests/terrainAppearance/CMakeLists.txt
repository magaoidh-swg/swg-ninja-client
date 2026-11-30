# shared procedural terrain appearance tests.
# Standalone use is not supported (the library needs most of the shared object graph): configure the top level project.
#
#   terrain_appearance_unit_test  the direction and traversal tables of TerrainQuadTree and the node functions that need no chunks
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_shared_terrain_appearance)
    return()
endif()

get_filename_component(SWG_TA_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

add_executable(terrain_appearance_unit_test terrain_appearance_unit_test.cpp)
target_link_libraries(terrain_appearance_unit_test PRIVATE swg_shared_terrain_appearance swg_shared_file swg_shared_config)
target_include_directories(terrain_appearance_unit_test PRIVATE ${SWG_TA_ROOT}/tests/foundation ${SWG_TA_ROOT}/src/client/terrain)
target_compile_features(terrain_appearance_unit_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(terrain_appearance_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
target_link_options(terrain_appearance_unit_test PRIVATE /MAP /DYNAMICBASE:NO)
add_test(NAME terrain_appearance_unit_test COMMAND terrain_appearance_unit_test)
set_tests_properties(terrain_appearance_unit_test PROPERTIES TIMEOUT 300)
