# swg_shared_game_space -- sharedGame space managers: Nebula / NebulaManager, ShipTurretManager, ShipComponentWeaponManager,
# AsteroidGenerationManager, HyperspaceManager, ShipComponentAttachmentManager, ShipTargeting, ShipDynamicsModel / ShipObjectInterface.
# Top-level integration (after src/shared/game/ship, src/shared/object, src/shared/game/objectTemplate, src/shared/random):
#     add_subdirectory(src/shared/game/space)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_shared_game_space CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_SPACE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_SPACE_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_SPACE_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)
    add_subdirectory(${SWG_SPACE_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_math)
    add_subdirectory(${SWG_SPACE_ROOT}/src/shared/math ${CMAKE_BINARY_DIR}/src_shared_math)
endif()
if(NOT TARGET swg_shared_game_ship)
    add_subdirectory(${SWG_SPACE_ROOT}/src/shared/game/ship ${CMAKE_BINARY_DIR}/src_shared_game_ship)
endif()
if(NOT TARGET swg_shared_object)
    add_subdirectory(${SWG_SPACE_ROOT}/src/shared/object ${CMAKE_BINARY_DIR}/src_shared_object)
endif()
if(NOT TARGET swg_shared_game_object_template)
    add_subdirectory(${SWG_SPACE_ROOT}/src/shared/game/objectTemplate ${CMAKE_BINARY_DIR}/src_shared_game_objectTemplate)
endif()

if(NOT TARGET swg_shared_game_space)
    add_library(swg_shared_game_space STATIC
        AsteroidGenerationManager.cpp
        HyperspaceManager.cpp
        Nebula.cpp
        NebulaManager.cpp
        ShipComponentAttachmentManager.cpp
        ShipComponentWeaponManager.cpp
        ShipDynamicsModel.cpp
        ShipTargeting.cpp
        ShipTurretManager.cpp)
    target_include_directories(swg_shared_game_space PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_shared_game_space PUBLIC swg_shared_game_ship swg_shared_game_object_template swg_shared_object swg_shared_math swg_shared_random
                          swg_shared_message_dispatch swg_shared_unicode swg_shared_utility swg_shared_object_template swg_shared_foundation_core)
    target_compile_features(swg_shared_game_space PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_shared_game_space PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
