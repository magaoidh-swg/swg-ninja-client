# swg_client_game_client_data_file -- clientGame's client data file (.cdf) system and GameLight:
#   ClientDataFile (load / preload / apply: child objects, lights, glows, damage levels, on/off objects, flags, banners, baked wearables, vehicle thrusters,
#   event -> effect bindings, ambient sounds, customization overrides, breakpoints, destruction effect / sequence), its data blocks (Breakpoint, ContrailData,
#   GlowData, InterpolatedSound, DestructionSequence, VehicleGroundEffectData, VehicleThrusterSoundData), ClientDataTemplateList (DataResourceList<ClientDataFile>)
#   and GameLight (point / flicker lights, GameLight::createLight).
# HardpointObject / InteriorEnvironmentBlock(Manager) are in src/client/object (swg_client_object).
#
# Top-level integration (after src/client [render world, object, game/object, game/objectTemplate], src/client/audio, src/client/game/effect,
# src/client/game/dynamics, src/client/skeletalAnimation/appearance, src/shared/objectDynamics, src/shared/customizationData, src/shared/game/customization):
#     add_subdirectory(src/client/game/clientDataFile)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_object swg_client_render_world swg_client_game_object swg_client_game_object_template swg_client_game_effect swg_client_game_dynamics
            swg_client_audio swg_client_shader swg_client_skeletal_appearance swg_shared_object swg_shared_object_dynamics swg_shared_object_template
            swg_shared_customization_data swg_shared_game_customization swg_shared_random swg_shared_math swg_shared_foundation_core swg_shared_utility)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/clientDataFile needs ${dep}")
    endif()
endforeach()

add_library(swg_client_game_client_data_file STATIC
    ClientDataFileExternals.cpp
    ClientDataFileParts.cpp
    ClientDataFileBlocks.cpp
    ClientDataFile.cpp
    ClientDataFileApply.cpp
    ClientDataTemplateList.cpp
    GameLight.cpp)
target_include_directories(swg_client_game_client_data_file PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_client_data_file PUBLIC
    swg_client_object swg_client_render_world swg_client_game_object swg_client_game_object_template swg_client_game_effect swg_client_game_dynamics
    swg_client_audio swg_client_shader swg_client_skeletal_appearance swg_shared_object swg_shared_object_dynamics swg_shared_object_template
    swg_shared_customization_data swg_shared_game_customization swg_shared_random swg_shared_math swg_shared_foundation_core swg_shared_utility)
target_compile_features(swg_client_game_client_data_file PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_client_data_file PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
