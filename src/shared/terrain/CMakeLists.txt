# Procedural terrain (.trn): parser, MultiFractal noise and exact height generator. Depends on the IFF reader and sharedRandom (RandomGenerator).
add_library(swg_shared_terrain STATIC MultiFractal.cpp TerrainLoader.cpp TerrainHeight.cpp ChunkGenerator.cpp TerrainModificationHelper.cpp)
target_include_directories(swg_shared_terrain PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_terrain PUBLIC swg_shared_random swg_shared_file)
target_compile_features(swg_shared_terrain PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_terrain PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
endif()
