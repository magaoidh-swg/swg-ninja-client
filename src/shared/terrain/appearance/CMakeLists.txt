# Shared procedural terrain appearance: ProceduralTerrainAppearance (+ Chunk, CreateChunkData), its template, TerrainAppearance, TerrainQuadTree, the shared
# TerrainObject and the SphereTree<Chunk const *> binding.
# Integrate from the top level with:
#     add_subdirectory(src/shared/terrain/appearance)    (after src/shared/object, src/shared/collision, src/shared/math, src/shared/diagnostics targets exist; the
#                                                          src/shared/terrain library itself is added by src/shared/CMakeLists.txt)
# the stand-in classes of src/client/game/core (TerrainObject, SetupSharedTerrain, ClientTerrainWorld) are deleted; SwgClient links this library.
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_shared_terrain OR NOT TARGET swg_shared_object OR NOT TARGET swg_shared_collision OR NOT TARGET swg_shared_math)
    message(FATAL_ERROR "src/shared/terrain/appearance needs swg_shared_terrain, swg_shared_object, swg_shared_collision and swg_shared_math: add them first")
endif()

if(NOT TARGET swg_shared_terrain_appearance)
    add_library(swg_shared_terrain_appearance STATIC
        ConfigSharedTerrain.cpp
        TerrainAppearance.cpp
        ProceduralTerrainAppearanceTemplate.cpp
        ProceduralTerrainAppearance.cpp
        TerrainModificationLayer.cpp
        TerrainQuadTree.cpp
        TerrainObject.cpp
        ChunkSphereTree.cpp
        SpaceTerrainAppearanceTemplate.cpp
        SpaceTerrainAppearance.cpp
        ServerTerrainAppearanceTemplate.cpp
        SetupSharedTerrain.cpp)
    target_include_directories(swg_shared_terrain_appearance PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_shared_terrain_appearance PUBLIC swg_shared_terrain swg_shared_object swg_shared_collision swg_shared_math swg_shared_foundation_core
                          swg_shared_random swg_shared_diagnostics swg_shared_file swg_shared_config
                          swg_shared_utility_services)   # FileName, the appearance name of the collidable flora (createFlora)
    target_compile_features(swg_shared_terrain_appearance PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_shared_terrain_appearance PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    # the x87 sequence of SpaceTerrainAppearanceTemplate::convertDegreesToRadians on x64 (ml64, cmake/SwgX87Asm.cmake; nothing on x86)
    swg_target_x87_asm(swg_shared_terrain_appearance TerrainAppearanceX87_x64.asm)
endif()
