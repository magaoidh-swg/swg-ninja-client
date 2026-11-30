# swg_client_terrain_space: the client terrain of a space zone -- ClientSpaceTerrainAppearanceTemplate ('STAT' binding), ClientSpaceTerrainAppearance and
# its SpaceEnvironment (lights, fog, environment map, sky box, stars, celestials, planets).
# The shared base classes are in src/shared/terrain/appearance.
# Integrate from the top level after src/shared/terrain/appearance, src/client/object, src/client/environment and src/client/environment/sky, before
# src/client/terrain/wiring (SetupClientTerrain::install binds the template).
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_terrain_appearance swg_client_environment swg_client_sky swg_client_render_world swg_client_object swg_client_graphics_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/terrain/space needs ${dep}")
    endif()
endforeach()

if(NOT TARGET swg_client_terrain_space)
    add_library(swg_client_terrain_space STATIC
        SpaceEnvironment.cpp
        ClientSpaceTerrainAppearance.cpp)
    target_include_directories(swg_client_terrain_space PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../../graphics/core/clientGraphics)
    target_link_libraries(swg_client_terrain_space PUBLIC swg_shared_terrain_appearance swg_client_environment swg_client_sky swg_client_render_world swg_client_object
                          swg_client_graphics_core swg_shared_object swg_shared_math swg_shared_foundation_core)
    target_compile_features(swg_client_terrain_space PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_client_terrain_space PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
