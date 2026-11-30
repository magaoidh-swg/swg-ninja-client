# swg_client_cui_options -- the options window: SwgCuiOpt (the tabbed window), SwgCuiOptBase (the controls that
# bind a slider / check box / combo box to a setting), the eleven panes, the seam to the settings' owners (SwgCuiOptExternals) and the
# factory registration "WS_Opt" (SwgCuiOptSetup).
#
# Top-level integration: add_subdirectory(src/client/swgUserInterface/options) after src/client/cuiGame/settings (it links that library and the owners of the settings the panes edit).
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_client_cui_settings)
    message(FATAL_ERROR "src/client/swgUserInterface/options needs swg_client_cui_settings: add src/client/cuiGame/settings first")
endif()

add_library(swg_client_cui_options STATIC
    CuiStringIdsOptions.cpp
    SwgCuiOpt.cpp
    SwgCuiOptBase.cpp
    SwgCuiOptExternals.cpp
    SwgCuiOptPanes.cpp
    SwgCuiOptPanes2.cpp
    SwgCuiOptSetup.cpp)
target_include_directories(swg_client_cui_options PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_options PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_options PUBLIC swg_client_cui_settings)
# SwgCuiOptChatColors' colour picker (cuiGame/dialogs), the chat colour tables (ClientTextManager, game/community), the palette (shared/math) and the printable
# text of a row (TextIterator, shared/game/packaging); none of them links this library
target_link_libraries(swg_client_cui_options PUBLIC swg_client_cui_dialogs swg_client_game_community swg_shared_math swg_shared_game_packaging swg_shared_foundation)
# the owners of the settings (each is optional so that a partial build still configures; the code needs all of them)
foreach(dep
        swg_client_audio swg_client_game_combat_visuals swg_client_skeletal_appearance swg_client_game_residual swg_client_object swg_client_terrain swg_client_game_spaceControl
        swg_client_game_camera swg_client_animation_controller swg_client_cui_overlays swg_client_cui_chat swg_client_cui_icons swg_client_userinterface swg_client_directInput
        swg_client_game_core swg_client_graphics_core swg_client_game_space_visuals swg_client_particle_runtime swg_client_game_player swg_client_object_special swg_client_environment
        swg_client_game_snapshot swg_shared_terrain_appearance swg_client_game_command swg_client_cui_text swg_client_ui_menu swg_client_ui_data swg_client_ui)
    if(TARGET ${dep})
        target_link_libraries(swg_client_cui_options PUBLIC ${dep})
    endif()
endforeach()
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_cui_options)
elseif(MSVC)
    target_compile_options(swg_client_cui_options PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
