# swg_client_cui_droid_command -- the droid command screen SwgCuiDroidCommand (registration "WS_DroidCommand" -> "/PDA.droidcommand")
# with its helper unit (SwgCuiDroidCommandHelpers), the string constants of its translation unit (SwgCuiDroidCommandStrings), the host
# seam (SwgCuiDroidCommandHost) and the registration / window action hook (SwgCuiDroidCommandSetup).
# Integration (top level): add_subdirectory(src/client/swgUserInterface/misc/droidCommand) after src/client/swgUserInterface/misc and before src/client/swgUserInterface/core;
# swg_client_swgcui_core links it and SwgCuiMediatorFactorySetup::install calls SwgCuiDroidCommandSetup::installMediators().
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_toolbar swg_client_cui_dialogs swg_client_game_object swg_client_game_datapad swg_client_game_residual
            swg_client_game_core swg_client_swgcui_container_providers swg_shared_object swg_shared_message_dispatch swg_shared_localization swg_shared_unicode swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/misc/droidCommand needs ${dep}: add the src/shared subdirectories, src/client and the screen libraries first")
    endif()
endforeach()

add_library(swg_client_cui_droid_command STATIC
    SwgCuiDroidCommand.cpp
    SwgCuiDroidCommandHelpers.cpp
    SwgCuiDroidCommandHost.cpp
    SwgCuiDroidCommandSetup.cpp
    SwgCuiDroidCommandStrings.cpp)
target_include_directories(swg_client_cui_droid_command PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_droid_command PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_droid_command PUBLIC
    swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_toolbar swg_client_cui_dialogs swg_client_game_object swg_client_game_datapad swg_client_game_residual
    swg_client_game_core swg_client_swgcui_container_providers swg_shared_object swg_shared_message_dispatch swg_shared_localization swg_shared_unicode swg_shared_foundation_core)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_cui_droid_command)
elseif(MSVC)
    target_compile_options(swg_client_cui_droid_command PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
