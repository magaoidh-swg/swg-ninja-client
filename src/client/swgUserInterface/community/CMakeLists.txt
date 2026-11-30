# swg_client_cui_community -- the community window: SwgCuiCommunity (the tabbed window) with its Personal, History, Character, Search,
# Friend and Ignore pages, WhoManager (the "requestCharacterMatch" command and the text lines of the found players), the message tags of the player callbacks, the seams to the
# PlayerObject functions (SwgCuiCommunityHost) and the Hosts of CommunityManager / MatchMakingManager / ClientTextManager (CommunityManagerBinding).
#
# Integration (top level): add_subdirectory(src/client/swgUserInterface/community) after src/client/swgUserInterface/auction (and thereby after swgUserInterface/character, social,
# toolbar, hud, cuiGame/managers + overlays, game/community, game/object, game/core, game/command, game/gameNetwork, game/world); add_subdirectory(swgCuiCommunity) to
# tests/CMakeLists.txt.
foreach(dep swg_client_cui_managers swg_client_cui_overlays swg_client_cui_text swg_client_cui_character swg_client_cui_social swg_client_hud swg_client_toolbar
            swg_client_game_community swg_client_game_object swg_client_game_object_social swg_client_game_core swg_client_game_command swg_client_game_game_network swg_client_game_world
            swg_client_game_residual swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu swg_shared_game_data swg_shared_skill_system)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/community needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_cui_community STATIC
    CommunityManagerBinding.cpp
    SwgCuiCommunity.cpp
    SwgCuiCommunity_Character.cpp
    SwgCuiCommunity_Friend.cpp
    SwgCuiCommunity_History.cpp
    SwgCuiCommunity_Ignore.cpp
    SwgCuiCommunity_Personal.cpp
    SwgCuiCommunity_Search.cpp
    SwgCuiCommunityHost.cpp
    SwgCuiCommunityMessages.cpp
    SwgCuiCommunitySetup.cpp
    WhoManager.cpp)
target_include_directories(swg_client_cui_community PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_community PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_community PUBLIC
    swg_client_cui_managers swg_client_cui_overlays swg_client_cui_text swg_client_cui_character swg_client_cui_social swg_client_hud swg_client_toolbar
    swg_client_game_community swg_client_game_object swg_client_game_object_social swg_client_game_core swg_client_game_command swg_client_game_game_network swg_client_game_world
    swg_client_game_residual swg_client_userinterface swg_client_ui_menu swg_client_ui_data swg_client_ui
    swg_shared_game_data swg_shared_skill_system swg_shared_message_dispatch swg_shared_network_messages swg_shared_localization swg_shared_unicode swg_shared_utility
    swg_shared_utility_services swg_shared_game_packaging swg_shared_object swg_shared_foundation_core swg_shared_diagnostics)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_cui_community)
elseif(MSVC)
    target_compile_options(swg_client_cui_community PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
