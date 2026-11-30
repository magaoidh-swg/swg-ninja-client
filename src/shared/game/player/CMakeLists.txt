# swg_shared_game_player -- sharedGame player data managers: FormManager, PlayerCreationManager, PlayerFormationManager, AppearanceManager,
# CollisionCallbackManager, ClientCombatManagerSupport.
# Top-level integration (after src/shared/game/data, src/shared/object, src/shared/objectTemplate, src/shared/skillSystem):  add_subdirectory(src/shared/game/player)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_shared_game_player CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_GP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_GP_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_GP_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)
    add_subdirectory(${SWG_GP_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_utility)
    add_subdirectory(${SWG_GP_ROOT}/src/shared/utility ${CMAKE_BINARY_DIR}/src_shared_utility)
endif()
if(NOT TARGET swg_shared_skill_system)
    add_subdirectory(${SWG_GP_ROOT}/src/shared/skillSystem ${CMAKE_BINARY_DIR}/src_shared_skillSystem)
endif()
if(NOT TARGET swg_shared_game_data)
    add_subdirectory(${SWG_GP_ROOT}/src/shared/game/data ${CMAKE_BINARY_DIR}/src_shared_game_data)
endif()
if(NOT TARGET swg_shared_object_template)
    add_subdirectory(${SWG_GP_ROOT}/src/shared/objectTemplate ${CMAKE_BINARY_DIR}/src_shared_objectTemplate)
endif()
if(NOT TARGET swg_shared_object)
    add_subdirectory(${SWG_GP_ROOT}/src/shared/object ${CMAKE_BINARY_DIR}/src_shared_object)
endif()

add_library(swg_shared_game_player STATIC
    AppearanceManager.cpp
    ClientCombatManagerSupport.cpp
    CollisionCallbackManager.cpp
    FormManager.cpp
    PlayerCreationManager.cpp
    SpeciesRestrictions.cpp
    PlayerFormationManager.cpp)
target_include_directories(swg_shared_game_player PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_game_player PUBLIC swg_shared_game_data swg_shared_skill_system swg_shared_object swg_shared_object_template swg_shared_utility
                      swg_shared_foundation_core swg_shared_config swg_shared_file swg_shared_foundation swg_shared_unicode swg_shared_math)
target_compile_features(swg_shared_game_player PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_game_player PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
endif()
