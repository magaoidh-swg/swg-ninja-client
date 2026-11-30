# swg_client_game_structure_placement -- the overhead camera of the structure placement mode --
# StructurePlacementCamera (the lot drawing helper, alter, setActive, drawScene).
#
# Top-level integration (after src/client/game/camera, graphics/renderWorld, objectSpecial, terrain and terrain/appearance, shared/lotManager):
#     add_subdirectory(src/client/game/structure/placement)
# GroundScene::init creates it as camera 6 (swg_client_game_core links this library).
cmake_minimum_required(VERSION 3.16)

set(SWG_PLACEMENT_DEPS swg_client_game_camera swg_client_graphics_core swg_client_render_world swg_client_shader swg_client_object_special swg_client_terrain
    swg_shared_terrain_appearance swg_shared_lot_manager swg_shared_collision swg_shared_object swg_shared_math swg_shared_diagnostics swg_shared_foundation_core)
foreach(dep ${SWG_PLACEMENT_DEPS})
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/structure/placement needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_game_structure_placement STATIC StructurePlacementCamera.cpp)
target_include_directories(swg_client_game_structure_placement PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_structure_placement PUBLIC ${SWG_PLACEMENT_DEPS})
target_compile_features(swg_client_game_structure_placement PUBLIC cxx_std_17)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_game_structure_placement)
elseif(MSVC)
    target_compile_options(swg_client_game_structure_placement PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
