# swg_client_terrain_wiring: everything that turns the reconstructed terrain libraries into the terrain of SwgClient
#   SetupClientTerrain::install (the file lives in src/client/terrain), the owner of the flora / water / environment objects of the appearance
#   (ClientTerrainCollaborators), the water objects of the generator's boundaries, TerrainShaderManager / TerrainSorterPrimitive (moved here from src/client/game/core when the
#   core TerrainObject / ClientTerrainWorld stand-in was deleted), and TerrainWiring (the seams of the environment classes, the terrain object of a scene, the world cell render hooks).
# Integrate from the top level after src/client/terrain/appearance, src/client/flora, src/client/water and src/client/environment/sky.
cmake_minimum_required(VERSION 3.16)

add_library(swg_client_terrain_wiring STATIC
    ../SetupClientTerrain.cpp
    TerrainShaderManager.cpp
    TerrainSorterPrimitive.cpp
    TerrainRiverWater.cpp
    TerrainWaterObjects.cpp
    ClientTerrainCollaborators.cpp
    TerrainWiring.cpp)
target_include_directories(swg_client_terrain_wiring PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(swg_client_terrain_wiring PUBLIC
    swg_client_terrain_appearance swg_client_terrain_space swg_client_terrain swg_client_flora swg_client_flora_radial swg_client_water swg_client_sky swg_client_environment
    swg_client_game_world swg_client_game_camera swg_client_object swg_client_object_special swg_client_render_world
    swg_client_graphics_render swg_client_graphics_core swg_client_shader swg_shared_terrain_appearance swg_shared_terrain swg_shared_object swg_shared_collision
    swg_shared_utility_services swg_shared_config swg_shared_math swg_shared_foundation)
target_compile_features(swg_client_terrain_wiring PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_terrain_wiring PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
