# swg_client_cui_controls -- the key mapping window: SwgCuiControlsMenu (the keybinding categories, rebind, the input scheme
# preset) with its key capture dialog CuiControlsMenuBindEntry, and the key / shift name texts of the bindings (CuiKeymap: input/inputnames.iff).
#   SwgCuiControlsMenu CuiControlsMenuBindEntry CuiKeymap
#
# Top-level integration: add_subdirectory(src/client/swgUserInterface/controls) after src/client/swgUserInterface/options (it needs cuiGame/settings, game/camera, userInterface, hud).
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu swg_client_hud swg_client_cui_settings swg_client_cui_text swg_client_game_camera
            swg_shared_inputMap swg_shared_ioWin swg_shared_message_dispatch swg_shared_localization swg_shared_unicode swg_shared_utility_services swg_shared_file)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/controls needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_cui_controls STATIC
    CuiControlsMenuBindEntry.cpp
    CuiKeymap.cpp
    SwgCuiControlsMenu.cpp)
target_include_directories(swg_client_cui_controls PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_controls PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_controls PUBLIC
    swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu swg_client_hud swg_client_cui_settings swg_client_cui_text swg_client_game_camera
    swg_shared_inputMap swg_shared_ioWin swg_shared_message_dispatch swg_shared_localization swg_shared_unicode swg_shared_utility_services swg_shared_file)
# the owners of the other things the window touches (each optional so that a partial configure still works; the code needs all of them)
foreach(dep swg_client_directInput swg_client_game_command swg_client_game_core swg_client_cui_dialogs swg_shared_foundation_core swg_shared_utility swg_shared_game_data
            swg_shared_diagnostics)
    if(TARGET ${dep})
        target_link_libraries(swg_client_cui_controls PUBLIC ${dep})
    endif()
endforeach()
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_cui_controls)
elseif(MSVC)
    target_compile_options(swg_client_cui_controls PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
