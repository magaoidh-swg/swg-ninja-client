# swg_client_game_dynamics -- clientGame dynamics and movement models: ShipWeaponBarrelDynamics, AsteroidDynamics, WingDynamics, ProjectileDynamics,
# DeadReckoningModel and DeadReckoningModelOmniDirectional (ranges
# VehicleHoverDynamicsClient is NOT reconstructed here: it needs ClientDataFile, ParticleEffectAppearance, SoundId state machines and
# the CreatureObject / ShipObject classes, none of which exist yet (listed as UNIMPLEMENTED in the function index).
# Integrate from the top level with (after src/shared/objectDynamics and src/client/audio):
#     add_subdirectory(src/client/game/dynamics)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_client_game_dynamics CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_CGD_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
if(NOT TARGET swg_shared_object_dynamics)
    add_subdirectory(${SWG_CGD_ROOT}/src/shared/objectDynamics ${CMAKE_BINARY_DIR}/src_shared_objectDynamics)
endif()
if(NOT TARGET swg_client_audio)
    add_subdirectory(${SWG_CGD_ROOT}/src/client/audio ${CMAKE_BINARY_DIR}/src_client_audio)
endif()

if(NOT TARGET swg_client_game_dynamics)
    add_library(swg_client_game_dynamics STATIC
        DeadReckoningModel.cpp
        DeadReckoningModelOmniDirectional.cpp
        ShipWeaponBarrelDynamics.cpp
        AsteroidDynamics.cpp
        ProjectileDynamics.cpp
        WingDynamics.cpp)
    target_include_directories(swg_client_game_dynamics PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_client_game_dynamics PUBLIC swg_shared_object_dynamics swg_client_audio swg_shared_object swg_shared_math swg_shared_foundation_core)
    target_compile_features(swg_client_game_dynamics PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_client_game_dynamics PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
