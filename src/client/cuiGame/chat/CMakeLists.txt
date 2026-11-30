# swg_client_cui_game_chat -- tells and the chat system listener:
#   CuiInstantMessageManager (/tell /reply /retell /ttell, the answers of the chat server, the AFK auto response), the instant message
#   StringIds (CuiStringIdsInstantMessage), the UI sound names (CuiSounds) and CuiChatRoomManagerListener (CmdStartScene, ChatOnConnectAvatar,
#   ChatFriendsListUpdate, ChatRoomList ... fanned out to the chat room manager, the community manager and the chat window).
#   The bindings (CuiChatBindings) plug the manager into CuiManagerManager and the four /tell family command functions into CommandCppFuncs.
# Top-level integration (after src/client/cuiGame/managers, src/client/swgUserInterface/chat, src/client/game/command, src/client/game/ship, and after
#   src/client/cuiGame/settings, which the chat room libraries below need):
#     add_subdirectory(src/client/cuiGame/chat)
# The neighbours (Game, GameNetwork, the sound player, the chat window line, the look-at target) are reached through CuiChatSystemHost; the chat room manager
# through CuiChatRoomManagerListener::RoomManager.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_cui_managers swg_client_cui_chat swg_client_game_command swg_client_game_community swg_client_userinterface swg_client_game_object swg_client_game_ship
            swg_shared_network_messages swg_shared_network_messages_chat swg_shared_message_dispatch swg_shared_localization swg_shared_unicode swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/cuiGame/chat needs ${dep}: add cuiGame/managers, swgUserInterface/chat, game/command, game/ship and the shared libraries first")
    endif()
endforeach()

add_library(swg_client_cui_game_chat STATIC
    CuiChatBindings.cpp
    CuiChatRoomManagerListener.cpp
    CuiChatSystemHost.cpp
    CuiCommandTableParser.cpp
    CuiInstantMessageManager.cpp
    CuiSounds.cpp
    CuiStringIdsInstantMessage.cpp)
target_include_directories(swg_client_cui_game_chat PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# CuiCommandTableParser listens to the jedi state transceiver whose tag (SwgCuiCharacterMessages::JediStateChanged) the character screens declare (header only)
target_include_directories(swg_client_cui_game_chat PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../swgUserInterface/character)
target_compile_features(swg_client_cui_game_chat PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_game_chat PUBLIC
    swg_client_cui_managers swg_client_cui_chat swg_client_game_command swg_client_game_community swg_client_userinterface swg_client_game_object swg_client_game_ship
    swg_shared_network_messages swg_shared_network_messages_chat swg_shared_message_dispatch swg_shared_localization swg_shared_unicode swg_shared_foundation_core
    swg_shared_command_parser swg_shared_game_data swg_shared_diagnostics)
if(MSVC)
    target_compile_options(swg_client_cui_game_chat PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

# The chat room manager (same directory, separate libraries).
# swg_client_cui_chat_rooms -- the chat room manager of the client: CuiChatRoomManager (room tree, enter / leave / create / destroy,
# invitations, bans, moderators, kicks, room messages, friends), CuiChatRoomDataNode (one tree node with its member lists) and CuiChatAvatarId.
#
# swg_client_cui_chat_rooms_bindings -- wiring: the CuiChatHost room seams and the real services of CuiChatRoomManager::Host (kept apart so that the core
# library and its tests do not need Game / CuiPreferences).
#
# Integration: add_subdirectory(src/client/cuiGame/chat) in the top-level CMakeLists.txt after src/client/cuiGame/settings (it needs swgUserInterface/chat, cuiGame/text,
# cuiGame/managers, cuiGame/settings, game/core, shared/network, shared/network/messages/chat and shared/messageDispatch); add_subdirectory(cuiChatRooms) in tests/CMakeLists.txt.
foreach(dep swg_client_cui_chat swg_client_cui_text swg_client_cui_managers swg_client_cui_settings swg_client_game_core swg_client_game_network swg_client_game_game_network swg_shared_network_messages
            swg_shared_network_messages_chat swg_shared_message_dispatch swg_shared_localization swg_shared_unicode swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/cuiGame/chat needs ${dep}: add the src/shared subdirectories, src/client, swgUserInterface/chat, cuiGame/text, cuiGame/managers and cuiGame/settings first")
    endif()
endforeach()

add_library(swg_client_cui_chat_rooms STATIC
    CuiChatAvatarId.cpp
    CuiChatRoomDataNode.cpp
    CuiChatRoomManager.cpp)
target_include_directories(swg_client_cui_chat_rooms PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_chat_rooms PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_chat_rooms PUBLIC
    swg_client_cui_chat swg_client_cui_text swg_shared_network_messages swg_shared_network_messages_chat swg_shared_message_dispatch swg_shared_localization
    swg_shared_unicode swg_shared_foundation_core)

add_library(swg_client_cui_chat_rooms_bindings STATIC
    CuiChatRoomChatHostBinding.cpp
    CuiChatRoomGameBinding.cpp
    CuiChatRoomNetworkBinding.cpp)
target_compile_features(swg_client_cui_chat_rooms_bindings PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_chat_rooms_bindings PUBLIC swg_client_cui_chat_rooms swg_client_cui_managers swg_client_cui_settings swg_client_game_core swg_client_game_network swg_client_game_game_network
    swg_client_cui_game_chat swg_client_userinterface)   # the listener and the CuiManagerManager steps

foreach(t swg_client_cui_chat_rooms swg_client_cui_chat_rooms_bindings)
    if(COMMAND swg_target_warnings)
        swg_target_warnings(${t})
    elseif(MSVC)
        target_compile_options(${t} PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endforeach()
