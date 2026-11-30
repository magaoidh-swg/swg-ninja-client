# swg_shared_game_data -- sharedGame data managers: CommandTable/Command, Mood/SpatialChat/GameLanguage/Socials/Travel managers,
# MountValidScaleRangeTable, WearableAppearanceMap, ConfigSharedGame, SetupSharedGame skeleton, SharedStringIds.
# Top-level integration (after src/shared/utility and src/shared/skillSystem):  add_subdirectory(src/shared/game/data)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_shared_game_data CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_GD_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_GD_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_GD_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)   # src/shared/terrain (pulled in by src/shared) links it
    add_subdirectory(${SWG_GD_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_utility)
    add_subdirectory(${SWG_GD_ROOT}/src/shared/utility ${CMAKE_BINARY_DIR}/src_shared_utility)
endif()
if(NOT TARGET swg_shared_skill_system)
    add_subdirectory(${SWG_GD_ROOT}/src/shared/skillSystem ${CMAKE_BINARY_DIR}/src_shared_skillSystem)
endif()

add_library(swg_shared_game_data STATIC
    Command.cpp
    CommandTable.cpp
    ConfigSharedGame.cpp
    GameDataLocalization.cpp
    GameLanguageManager.cpp
    MoodManager.cpp
    MountValidScaleRangeTable.cpp
    SetupSharedGame.cpp
    SharedStringIds.cpp
    SocialsManager.cpp
    SpatialChatManager.cpp
    TravelManager.cpp
    WearableAppearanceMap.cpp)
target_include_directories(swg_shared_game_data PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_game_data PUBLIC swg_shared_skill_system swg_shared_utility swg_shared_foundation_core swg_shared_config swg_shared_file swg_shared_foundation
    swg_shared_localization swg_shared_game_packaging)   # SetupSharedGame installs LocalizationManager, GameScheduler, TextManager
# SetupSharedGame::install calls AppearanceManager / ClientCombatManagerSupport / PlayerFormationManager (src/shared/game/player, which links
# this library back: a cycle between two STATIC libraries, which CMake supports).  The top-level build adds src/shared/game/player after this directory.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR AND NOT TARGET swg_shared_game_player)
    add_subdirectory(${SWG_GD_ROOT}/src/shared/game/player ${CMAKE_BINARY_DIR}/src_shared_game_player)
endif()
target_link_libraries(swg_shared_game_data PUBLIC swg_shared_game_player)
# SetupSharedGame::install also installs the ship data (src/shared/game/ship, b08) and the space managers (src/shared/game/space, b09); the top-level
# build adds both after this directory.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR AND NOT TARGET swg_shared_game_space)
    add_subdirectory(${SWG_GD_ROOT}/src/shared/game/space ${CMAKE_BINARY_DIR}/src_shared_game_space)
endif()
target_link_libraries(swg_shared_game_data PUBLIC swg_shared_game_space swg_shared_game_ship)
target_compile_features(swg_shared_game_data PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_game_data PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
endif()
