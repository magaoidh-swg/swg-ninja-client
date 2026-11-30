# swg_client_cui_command -- the command browser and the macro editor: SwgCuiCommandBrowser (the abilities / social /
# mood / chatter / macro icon lists that feed the toolbar), SwgCuiNewMacro (the macro name / text / icon editor), the seams of both (CommandHost) and the registration of the
# package's mediators (CommandSetup: "WS_CommandBrowser", "WS_ControlsMenu").
#
# Top-level integration: add_subdirectory(src/client/swgUserInterface/command) after src/client/swgUserInterface/controls; SwgCuiMediatorFactorySetup (swgUserInterface/core) calls
# CommandSetup::installMediators().
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_cui_controls swg_client_toolbar swg_client_cui_icons swg_client_cui_managers swg_client_cui_overlays swg_client_game_command swg_client_game_core
            swg_client_game_object swg_client_game_datapad swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu swg_shared_game_data swg_shared_utility
            swg_shared_unicode swg_shared_localization swg_shared_message_dispatch swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/command needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_cui_command STATIC
    CommandHost.cpp
    CommandSetup.cpp
    SwgCuiCommandBrowser.cpp
    SwgCuiNewMacro.cpp)
target_include_directories(swg_client_cui_command PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_command PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_command PUBLIC
    swg_client_cui_controls swg_client_toolbar swg_client_cui_icons swg_client_cui_managers swg_client_cui_overlays swg_client_game_command swg_client_game_core
    swg_client_game_object swg_client_game_datapad swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu swg_shared_game_data swg_shared_utility
    swg_shared_unicode swg_shared_localization swg_shared_message_dispatch swg_shared_foundation_core)
foreach(dep swg_client_cui_settings swg_client_cui_dialogs swg_client_game_camera swg_shared_skill_system swg_shared_diagnostics)
    if(TARGET ${dep})
        target_link_libraries(swg_client_cui_command PUBLIC ${dep})
    endif()
endforeach()
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_cui_command)
elseif(MSVC)
    target_compile_options(swg_client_cui_command PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
