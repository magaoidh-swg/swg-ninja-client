# swg_client_game_mount_tables / swg_client_game_mount -- the client mount layer:
#   swg_client_game_mount_tables   SaddleManager's three sorted saddle tables: entry classes, loaders (datatables/mount/*.iff), install / remove and the equal_range
#                                  lookups (without the mount functions).  Needs only foundation / DataTable.
#   swg_client_game_mount          the mount side of SaddleManager (dressing, saddle attachment, saddle object lookup), RiderSpineTransformModifier
#                                  and WanderController.
#
# Top-level integration (after src/client/game/object, src/client/skeletalAnimation/appearance, src/client/skeletalAnimation/controller, src/client/graphics/renderWorld,
# src/shared/game/data and src/shared/diagnostics):
#     add_subdirectory(src/client/game/mount)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_foundation_core swg_shared_utility swg_shared_object swg_shared_math swg_shared_random swg_shared_config swg_shared_diagnostics swg_shared_game_data
            swg_shared_object_dynamics swg_shared_customization_data swg_client_game_object swg_client_skeletal_appearance swg_client_animation_controller swg_client_render_world)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/mount needs ${dep}: add the src/shared, src/client/skeletalAnimation and src/client/graphics subdirectories first")
    endif()
endforeach()

add_library(swg_client_game_mount_tables STATIC SaddleTables.cpp)
target_include_directories(swg_client_game_mount_tables PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_mount_tables PUBLIC swg_shared_foundation_core swg_shared_utility swg_shared_object)
target_compile_features(swg_client_game_mount_tables PUBLIC cxx_std_17)

add_library(swg_client_game_mount STATIC
    SaddleExternals.cpp
    SaddleManager.cpp
    RiderSpineTransformModifier.cpp
    WanderController.cpp)
target_include_directories(swg_client_game_mount PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_mount PUBLIC swg_client_game_mount_tables swg_client_game_object swg_client_skeletal_appearance swg_client_animation_controller
    swg_client_render_world swg_shared_game_data swg_shared_object_dynamics swg_shared_customization_data swg_shared_object swg_shared_math swg_shared_random swg_shared_config
    swg_shared_diagnostics swg_shared_foundation_core)
target_compile_features(swg_client_game_mount PUBLIC cxx_std_17)

if(MSVC)
    # /wd4458: the callback-owner parameter name of src/shared/autoDelta/AutoDelta{Map,Set,Vector}.h (pulled in through CreatureObject.h) hides a member
    foreach(t swg_client_game_mount_tables swg_client_game_mount)
        target_compile_options(${t} PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endforeach()
endif()
