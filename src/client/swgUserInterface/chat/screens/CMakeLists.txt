# The chat room screens and the chat input helpers.
#
# swg_client_cui_chat_screens -- SwgCuiChatRooms (the room browser), SwgCuiChatRoomsCreate / Who / Ban / Invite, SwgCuiChatWindowTabEditor (SwgCuiChatWindow::TabEditor),
#   SwgCuiCommandParserChatRoom ("/chatRoom"), SwgCuiCommandParserUI ("/ui" with the messagebox / show / chatBubble sub parsers), CuiConsoleHelper (chat input: history,
#   repeat / substitution, tab completion, alias recursion guard, "/pause"), and the SwgCuiChatRoomsHost seam (UITreeView, CuiActionManager).  The classes reach the rest of
#   the client through Host structs / the manager libraries; a seam that is not bound logs UNIMPLEMENTED.
# swg_client_cui_chat_screens_bindings -- SwgCuiChatScreensSetup: the mediator registration and the real services of the hosts (CuiPreferences, CuiSettings, InputScheme,
#   CuiChatBubbleManager, CuiMessageBox, CuiSystemMessageManager, CuiSoundManager, CuiManagersHost).  The executable links this one.
# swg_client_cui_chat_screens_parser_hook -- SwgCuiChatScreensSetup::installParserHooks: the sub parser hook of the default command parser (SwgCuiCommandParserDefault) and its
#   gameOptionChanged binding (SwgCuiOptExternals).  linked into SwgClient through the bindings library (the AbstractFile clash is resolved: one AbstractFile class)
#   installMediators calls installParserHooks, before any chat window creates its parser.
#
# Integration (top level): add_subdirectory(src/client/swgUserInterface/chat/screens) after src/client/cuiGame/service (it needs swgUserInterface/chat, cuiGame/chat + settings +
# managers + overlays, game/camera, swgUserInterface/hud, uiData, shared/game/packaging) and before swgUserInterface/core; SwgCuiMediatorFactorySetup::install calls
# SwgCuiChatScreensSetup::installMediators(); add_subdirectory(swgCuiChatScreens) in tests/CMakeLists.txt.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_cui_chat swg_client_cui_chat_rooms swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_hud swg_shared_command_parser
            swg_shared_game_packaging swg_shared_message_dispatch swg_shared_localization swg_shared_unicode swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/chat/screens needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_cui_chat_screens STATIC
    SwgCuiChatRooms.cpp
    SwgCuiChatRoomsBan.cpp
    SwgCuiChatRoomsCreate.cpp
    SwgCuiChatRoomsHost.cpp
    SwgCuiChatRoomsInvite.cpp
    SwgCuiChatRoomsWho.cpp
    SwgCuiChatWindowRoomCallbacks.cpp
    SwgCuiChatWindowTabEditor.cpp
    SwgCuiCommandParserChatRoom.cpp
    SwgCuiCommandParserUI.cpp)
target_include_directories(swg_client_cui_chat_screens PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_chat_screens PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_chat_screens PUBLIC
    swg_client_cui_chat swg_client_cui_chat_rooms swg_client_userinterface swg_client_hud swg_client_ui swg_client_ui_data swg_shared_command_parser swg_shared_game_packaging
    swg_shared_message_dispatch swg_shared_localization swg_shared_unicode swg_shared_foundation_core)

add_library(swg_client_cui_chat_screens_parser_hook STATIC SwgCuiChatScreensParserHook.cpp)
target_compile_features(swg_client_cui_chat_screens_parser_hook PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_chat_screens_parser_hook PUBLIC swg_client_cui_chat_screens swg_client_cui_chat swg_client_cui_options)

add_library(swg_client_cui_chat_screens_bindings STATIC SwgCuiChatScreensSetup.cpp SwgCuiChatWindowBindings.cpp)
target_compile_features(swg_client_cui_chat_screens_bindings PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_chat_screens_bindings PUBLIC swg_client_cui_chat_screens swg_client_cui_chat_screens_parser_hook)
# SwgCuiChatWindowBindings: the transceivers and seams of the chat window -- the instant message manager and the "commands" parser (cuiGame/chat), CuiDragInfo
# (cuiGame/icons), WhoManager / SwgCuiCommunityMessages (swgUserInterface/community, configured later: linked by name), Game (game/core).  None of them links this library.
target_link_libraries(swg_client_cui_chat_screens_bindings PUBLIC swg_client_cui_game_chat swg_client_cui_icons swg_client_cui_community swg_client_game_core)
foreach(optional swg_client_cui_settings swg_client_game_camera swg_client_cui_overlays swg_client_cui_managers)
    if(TARGET ${optional})
        target_link_libraries(swg_client_cui_chat_screens_bindings PUBLIC ${optional})
    else()
        message(FATAL_ERROR "src/client/swgUserInterface/chat/screens needs ${optional} for the bindings: add it first")
    endif()
endforeach()

foreach(t swg_client_cui_chat_screens swg_client_cui_chat_screens_parser_hook swg_client_cui_chat_screens_bindings)
    if(COMMAND swg_target_warnings)
        swg_target_warnings(${t})
    elseif(MSVC)
        target_compile_options(${t} PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endforeach()
