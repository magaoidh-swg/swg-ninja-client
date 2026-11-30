# terrain_heightmap: renders/queries a planet's procedural height from the game installation (see terrain_heightmap.cpp).
# The installation is named at run time (--client <dir>, else the environment variable SWG_CLIENT_DIR); SWG_CLIENT_DIR of the configure, when
# it is set (cmake/SwgInstall.cmake), is the compiled default.
# A developer tool: part of the default build only with the tests (SWG_BUILD_TESTS=ON), which keeps it compiling; otherwise
# `cmake --build --preset <preset> --target terrain_heightmap` builds it on request.
add_executable(terrain_heightmap terrain_heightmap.cpp)
if(NOT SWG_BUILD_TESTS)
    set_target_properties(terrain_heightmap PROPERTIES EXCLUDE_FROM_ALL ON)
endif()
target_link_libraries(terrain_heightmap PRIVATE swg_shared_terrain swg_shared_file swg_shared_config swg_shared_foundation)
if(SWG_CLIENT_DIR)
    get_filename_component(SWG_CLIENT_DIR_ABS "${SWG_CLIENT_DIR}" ABSOLUTE)
    target_compile_definitions(terrain_heightmap PRIVATE SWG_DEFAULT_CLIENT_DIR="${SWG_CLIENT_DIR_ABS}")
endif()
target_include_directories(terrain_heightmap PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(terrain_heightmap PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(terrain_heightmap PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
endif()

# swg_client_terrain: the client side of the procedural terrain (ClientProceduralTerrainAppearance statics, ShaderSet, ClientChunk::create, blend selection,
# sorter batching, array pools, tables). Needs the render pipeline / shader / collision / utility libraries of the full tree.
if(TARGET swg_client_graphics_render AND TARGET swg_client_shader AND TARGET swg_shared_collision AND TARGET swg_shared_utility_services AND NOT TARGET swg_client_terrain)
    add_library(swg_client_terrain STATIC
        ClientTerrainTables.cpp ClientTerrainArrayPools.cpp ClientTerrainShaderSet.cpp ClientTerrainBlend.cpp ClientTerrainChunk.cpp ClientProceduralTerrainAppearance.cpp ConfigClientTerrain.cpp ClientTerrainSorterNode.cpp ClientTerrainSorter.cpp)
    target_include_directories(swg_client_terrain PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../graphics/core/clientGraphics)
    # the class declaration derives from ProceduralTerrainAppearance: the headers of the shared appearance library are needed, the library itself is linked by
    # src/client/terrain/appearance (SetupClientTerrain.cpp moved to src/client/terrain/wiring)
    if(TARGET swg_shared_terrain_appearance)
        get_target_property(SWG_SHARED_TERRAIN_APPEARANCE_INCLUDES swg_shared_terrain_appearance INTERFACE_INCLUDE_DIRECTORIES)
        target_include_directories(swg_client_terrain PUBLIC ${SWG_SHARED_TERRAIN_APPEARANCE_INCLUDES})
    endif()
    target_link_libraries(swg_client_terrain PUBLIC swg_shared_terrain swg_shared_collision swg_shared_utility_services swg_client_graphics_render swg_client_shader swg_shared_config swg_shared_math swg_shared_foundation)
    target_compile_features(swg_client_terrain PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_client_terrain PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
    endif()
endif()
