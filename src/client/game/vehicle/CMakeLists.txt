# swg_client_game_vehicle -- the hover vehicle (speeder bike) client dynamics:
#   VehicleHoverDynamicsClient (engine sounds, thruster particles, ground effects, rider lean)
#   VehicleHoverProbes         (the terrain probes of VehicleHoverDynamics::alter)
#   VehicleHoverBinding        (binds VehicleHoverDynamics::externals() and SaddleExternals::createVehicleHoverDynamicsClient)
#   TangibleNameDecoration     (binds ClientObjectExternals::tangibleDecorateName -- the vehicle destroyed / disabled and corpse names, through the prose formatter)
#
# Top-level integration (after src/client/game/mount, game/clientDataFile, game/player, particle/runtime, shared/terrain/appearance, shared/collision):
#     add_subdirectory(src/client/game/vehicle)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_mount swg_client_game_object swg_client_game_client_data_file swg_client_game_player swg_client_particle_runtime swg_shared_terrain_appearance
            swg_shared_collision_world swg_shared_collision_floor swg_shared_object_dynamics swg_shared_customization_data swg_client_audio swg_client_render_world)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/vehicle needs ${dep}: add its subdirectory first")
    endif()
endforeach()

add_library(swg_client_game_vehicle STATIC
    VehicleHoverProbes.cpp
    VehicleHoverDynamicsClient.cpp
    VehicleHoverBinding.cpp
    TangibleNameDecoration.cpp)
target_include_directories(swg_client_game_vehicle PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_vehicle PUBLIC
    swg_client_game_mount swg_client_game_object swg_client_game_client_data_file swg_client_game_player swg_client_particle_runtime swg_shared_terrain_appearance
    swg_shared_collision_world swg_shared_collision_floor swg_shared_object_dynamics swg_shared_customization_data swg_client_audio swg_client_render_world
    # CuiStringVariablesManager (the prose of the vehicle / corpse names)
    swg_client_cui_text
    swg_shared_object swg_shared_math swg_shared_foundation_core)
target_compile_features(swg_client_game_vehicle PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_vehicle PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
