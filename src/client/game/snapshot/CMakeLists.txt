# swg_client_game_snapshot -- clientGame WorldSnapshot (the static world: snapshot/<scene>.ws plus the buildout tables, real object creation for buildings, their cells and
# the objects inside), ClientInteriorLayoutManager (.ilf client only interior decoration), the PortalProperty cell object factory hooks and the building interior layout
# hooks.
#
# Top-level integration (after src/client/game/object, src/client/game/objectTemplate, src/client/graphics/renderWorld, src/shared/utility/services):
#     add_subdirectory(src/client/game/snapshot)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_object swg_client_game_object_template swg_client_render_world swg_shared_object swg_shared_object_template swg_shared_utility
            swg_shared_utility_services swg_shared_math swg_shared_foundation_core swg_shared_diagnostics swg_shared_config swg_shared_debug)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/snapshot needs ${dep}")
    endif()
endforeach()

add_library(swg_client_game_snapshot STATIC
    SnapshotDiag.cpp
    WorldSnapshot.cpp
    WorldSnapshotEngine.cpp
    ClientInteriorLayoutManager.cpp
    BuildingInteriorLayouts.cpp
    CellObjectHooks.cpp)
target_include_directories(swg_client_game_snapshot PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_snapshot PUBLIC
    swg_client_game_object swg_client_game_object_template swg_client_render_world swg_shared_object swg_shared_object_template swg_shared_utility
    swg_shared_utility_services swg_shared_math swg_shared_foundation_core swg_shared_diagnostics swg_shared_config swg_shared_debug
    swg_shared_frame_stutter)   # improved, diagnostics: the "snapshotUpdate" scope of the "[stutter]" lines
target_compile_features(swg_client_game_snapshot PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_snapshot PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
