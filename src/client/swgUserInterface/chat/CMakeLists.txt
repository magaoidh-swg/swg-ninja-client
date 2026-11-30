# swg_client_cui_chat -- the chat user interface: CuiChatManager (settings, avatar names, prose), CuiChatParser (the chat box line parser),
# CuiSpatialChatManager (received / sent spatial chat), CuiChatFormatter (the brief / Diku / prose line layouts), the chat window tab data and the
# command line dispatch.
#
# Integration: add_subdirectory(src/client/swgUserInterface/chat) in the top-level CMakeLists.txt after src/client (userInterface), src/client/game/community,
# src/client/game/datapad, src/client/game/command and src/shared/game/data; add_subdirectory(swgCuiChat) in tests/CMakeLists.txt.  The game objects the
# chat code talks to are reached through the CuiChatHost seam (CuiChatHost.h); the executable installs a host that forwards to Game / ClientObject / the
# command queue, until then the default host logs UNIMPLEMENTED.
add_library(swg_client_cui_chat STATIC
    ConfigClientUserInterfaceChat.cpp
    CuiChatExternals.cpp
    CuiChatFormatter.cpp
    CuiChatManager.cpp
    CuiChatParserStrategy.cpp
    CuiChatParser.cpp
    CuiChatText.cpp
    CuiConsoleHelper.cpp
    CuiFontSizer.cpp
    CuiSpatialChatManager.cpp
    SwgCuiChatMessages.cpp
    SwgCuiChatWindow.cpp
    SwgCuiChatWindowMediator.cpp
    SwgCuiChatWindowChannelId.cpp
    SwgCuiChatWindowTab.cpp
    SwgCuiCommandParserDefault.cpp)
target_include_directories(swg_client_cui_chat PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../../../shared/network/messages/world)
target_compile_features(swg_client_cui_chat PUBLIC cxx_std_17)
# swg_client_hud (CuiWorkspace: torn-off windows, the font sizer, the drag opacities) and swg_client_cui_text (CuiStringVariablesManager: the friend / ignore /
# who count lines); neither links this library
target_link_libraries(swg_client_cui_chat PUBLIC swg_client_hud swg_client_cui_text)
target_link_libraries(swg_client_cui_chat PUBLIC
    swg_client_game_command swg_client_game_community swg_client_game_commerce swg_client_game_datapad swg_shared_command_parser swg_shared_crash_report swg_shared_log swg_client_userinterface swg_client_ui_data swg_client_ui_menu swg_client_ui swg_shared_game_data swg_shared_localization swg_shared_unicode swg_shared_random
    swg_shared_message_dispatch swg_shared_network_messages swg_shared_utility_services swg_shared_math swg_shared_config swg_shared_diagnostics swg_shared_foundation_core)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_cui_chat)
elseif(MSVC)
    target_compile_options(swg_client_cui_chat PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
