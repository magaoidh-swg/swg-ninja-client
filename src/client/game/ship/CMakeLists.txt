# swg_client_game_ship -- clientGame ShipObject: the ship object with its component accessors / install / baselines,
# ShipObjectAttachments, ShipObjectEffects (state half), the weapon / targeting / missile code, the destruction split and DynamicDebrisObject.
# The controllers / cameras, space managers, ClientDataFile, MissileManager, particle / sound render half and DynamicMeshAppearance
# splitting are reached through ShipObjectExternals (default implementations log UNIMPLEMENTED).
# Top-level integration (after src/client/game/dynamics and src/shared/game/space):   add_subdirectory(src/client/game/ship)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_object swg_shared_game_ship swg_client_game_ship_component swg_shared_game_space swg_client_game_dynamics swg_shared_autodelta
            swg_shared_object swg_shared_message_dispatch swg_shared_container swg_shared_customization_data swg_client_environment)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/ship needs ${dep}: add it to the top-level CMakeLists first")
    endif()
endforeach()

add_library(swg_client_game_ship STATIC
    ShipObjectExternals.cpp
    ShipObject.cpp
    ShipObjectComponents.cpp
    ShipObjectWeapons.cpp
    ShipObjectUpdate.cpp
    ShipObjectSplit.cpp
    ShipObjectAttachments.cpp
    ShipObjectEffects.cpp
    ShipObjectDestruction.cpp
    DynamicDebrisObject.cpp
    DynamicDebrisObjectSplit.cpp        # the pieces of a destroyed ship
    DynamicDebrisObjectFallToward.cpp)  # a piece near a big ship / the player's ship
target_include_directories(swg_client_game_ship PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_ship PUBLIC
    swg_client_game_object swg_shared_game_ship swg_client_game_ship_component swg_shared_game_space swg_client_game_dynamics swg_shared_autodelta
    swg_shared_object swg_shared_message_dispatch swg_shared_container swg_shared_customization_data swg_client_environment swg_client_game_core swg_shared_diagnostics swg_shared_math
    swg_shared_random swg_shared_utility swg_shared_localization swg_shared_unicode
    swg_client_object_dynamic_mesh swg_client_particle_runtime swg_client_object)   # DynamicDebrisObjectSplit (DynamicMeshAppearance, particle / swoosh tests)
target_compile_features(swg_client_game_ship PUBLIC cxx_std_17)
if(MSVC)
    # /wd4458: the callback-owner parameter name of src/shared/autoDelta/AutoDelta{Map,Set,Vector}.h (not owned by this package) hides a member
    target_compile_options(swg_client_game_ship PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
