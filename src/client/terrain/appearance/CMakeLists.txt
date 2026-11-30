# swg_client_terrain_appearance: ClientProceduralTerrainAppearance proper: the level of detail selector over the shared terrain quad tree, the chunk request
# machinery, the appearance object itself, its ClientChunk and the appearance template.
# Integrate from the top level with:
#     add_subdirectory(src/client/terrain/appearance)   (after src/shared/terrain/appearance and after the swg_client_terrain library exists)
# NOTE: like swg_shared_terrain_appearance this library carries the real shared TerrainObject classes: never link it into a binary that also links the stand-in
# (src/client/game/core TerrainObject / SetupSharedTerrain over ClientTerrainWorld).
cmake_minimum_required(VERSION 3.16)

if(TARGET swg_client_terrain AND TARGET swg_shared_terrain_appearance AND NOT TARGET swg_client_terrain_appearance)
    add_library(swg_client_terrain_appearance STATIC
        ClientTerrainLevelOfDetail.cpp
        ClientTerrainClientChunk.cpp
        ClientTerrainAppearance.cpp
        ClientTerrainAppearanceTemplate.cpp
        ClientTerrainRadarMap.cpp)
    target_include_directories(swg_client_terrain_appearance PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_client_terrain_appearance PUBLIC swg_client_terrain swg_shared_terrain_appearance swg_shared_terrain swg_shared_object swg_shared_collision
                          swg_shared_utility_services swg_shared_config swg_shared_math swg_shared_foundation swg_shared_diagnostics swg_client_render_world swg_client_graphics_core swg_client_graphics_render)
    # [ClientImprovements] safeTeardown is read through the shared reader (ClientProceduralTerrainAppearance::configureSafeTeardown)
    target_link_libraries(swg_client_terrain_appearance PRIVATE swg_shared_client_improvements)
    target_compile_features(swg_client_terrain_appearance PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_client_terrain_appearance PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
