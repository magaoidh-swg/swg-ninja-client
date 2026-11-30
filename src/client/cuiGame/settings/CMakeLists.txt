# swg_client_cui_settings -- the persistence of the user interface: ConfigClientUserInterface (the [ClientUserInterface] keys that are not
# chat keys, install + accessors), CuiPreferences (the values every screen reads, their callbacks, the option manager registration),
# CuiSettings (the per-character window settings file profiles/<station>/<cluster>/<id>.uis) and the CuiSettingsExternals seams.
#
# Top-level integration: add_subdirectory(src/client/cuiGame/settings) after src/client/userInterface and src/client/game/core / game/object (it needs Game, PlayerObject, CuiManager,
# DirectInput, Graphics, the UI palette classes and the option managers); the options screens (src/client/swgUserInterface/options) link it.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_userinterface swg_client_ui swg_client_game_core swg_client_game_object swg_client_directInput swg_client_graphics_core swg_shared_utility_services
            swg_shared_config swg_shared_file swg_shared_unicode swg_shared_diagnostics swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/cuiGame/settings needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_cui_settings STATIC
    ConfigClientUserInterface.cpp
    CuiActionManager.cpp
    CuiPreferences.cpp
    CuiSettings.cpp
    CuiSettingsExternals.cpp)
target_include_directories(swg_client_cui_settings PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_settings PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_settings PUBLIC
    swg_client_userinterface swg_client_ui swg_client_game_core swg_client_game_object swg_client_directInput swg_client_graphics_core swg_shared_utility_services
    swg_shared_config swg_shared_file swg_shared_unicode swg_shared_diagnostics swg_shared_foundation_core)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_cui_settings)
elseif(MSVC)
    target_compile_options(swg_client_cui_settings PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
