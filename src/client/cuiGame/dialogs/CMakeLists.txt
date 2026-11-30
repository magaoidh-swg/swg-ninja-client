# swg_client_cui_dialogs -- the generic dialogs and the NPC conversation menu of the client:
#   CuiBackdrop, CuiColorPicker, CuiKeypad, CuiHueObject, CuiTransfer, CuiTransition, CuiInputBox /
#   CuiSetName, CuiNotepad, CuiMoney, CuiConversationMenu, their 169 StringIds and the
#   mediator factory registrations.
#
# Integration (top level): add_subdirectory(src/client/cuiGame/dialogs) after src/client/cuiGame/managers, cuiGame/overlays, swgUserInterface/hud and game/object;
# add_subdirectory(cuiSuiDialogs) in tests/CMakeLists.txt.  The neighbours (customization variables, the volume page widget, sound, the camera projection of the conversation
# menu) are reached through CuiDialogsHost; the network commands through CuiManagersHost.
foreach(dep swg_client_cui_managers swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu swg_client_game_object swg_shared_message_dispatch)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/cuiGame/dialogs needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_cui_dialogs STATIC
    CuiBackdrop.cpp
    CuiColorPicker.cpp
    CuiConversationMenu.cpp
    CuiDialogsHost.cpp
    CuiDialogsSetup.cpp
    CuiHueObject.cpp
    CuiInputBox.cpp
    CuiKeypad.cpp
    CuiMoney.cpp
    CuiNotepad.cpp
    CuiStringIdsDialogs.cpp
    CuiTransfer.cpp
    CuiTransition.cpp)
target_include_directories(swg_client_cui_dialogs PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_dialogs PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_dialogs PUBLIC swg_client_cui_managers swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu swg_client_game_object
    swg_shared_message_dispatch swg_shared_localization swg_shared_unicode swg_shared_utility swg_shared_diagnostics swg_shared_foundation_core)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_cui_dialogs)
elseif(MSVC)
    target_compile_options(swg_client_cui_dialogs PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
