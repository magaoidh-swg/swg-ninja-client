# swg_client_cui_managers -- the network facing clientUserInterface game managers without widgets:
#   CuiSystemMessageManager, CuiSkillManager, CuiPoiManager and the further managers,
#   and CuiCraftManager + its host.
# Top-level integration (after src/client, src/client/game/community, src/client/game/commerce, src/client/game/crafting, src/client/cuiGame/text, src/shared/skillSystem,
# src/shared/game/data, src/shared/game/draftSchematicGroup, src/shared/utility/services):
#     add_subdirectory(src/client/cuiGame/managers)
# The neighbours (Game, the command queue, the network hub, the settings, the message boxes) are reached through CuiManagersHost and the Host of CuiPoiManager.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_userinterface swg_client_game_manufacture swg_shared_object swg_client_game_community swg_client_game_commerce swg_client_game_crafting swg_client_cui_text swg_client_cui_chat swg_client_ui swg_client_game_object swg_shared_network_messages swg_shared_network_messages_chat swg_shared_game_packaging
            swg_shared_message_dispatch swg_shared_localization swg_shared_unicode swg_shared_utility swg_shared_utility_services swg_shared_skill_system swg_shared_game_data
            swg_shared_game_draft_schematic_group swg_shared_object_template swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/cuiGame/managers needs ${dep}: add the src/shared subdirectories and src/client first")
    endif()
endforeach()

add_library(swg_client_cui_managers STATIC
    AttachmentData.cpp
    CuiConversationManager.cpp
    CuiCraftManager.cpp
    CuiCraftManagerHost.cpp
    CuiInventoryManager.cpp
    CuiLocationManager.cpp
    CuiManagersHost.cpp
    CuiPersistentMessageManager.cpp
    CuiPoiManager.cpp
    CuiSecureTradeManager.cpp
    CuiSkillManager.cpp
    CuiStringIdsCraft.cpp
    CuiStringIdsPersistentMessage.cpp
    CuiStringIdsSkill.cpp
    CuiStringIdsUi.cpp
    CuiSystemMessageManager.cpp)
target_include_directories(swg_client_cui_managers PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_cui_managers PUBLIC
    swg_client_game_game_network   # CuiManagersHost::sendNetworkMessage is GameNetwork::send
    swg_client_game_structure      # CuiManagersHost::getSplittableContainer casts to FactoryObject
    swg_client_userinterface swg_client_game_manufacture swg_shared_object swg_client_game_community swg_client_game_commerce swg_client_game_crafting swg_client_cui_text swg_client_cui_chat swg_client_ui swg_client_game_object swg_shared_network_messages swg_shared_network_messages_chat swg_shared_game_packaging
    swg_shared_message_dispatch swg_shared_localization swg_shared_unicode swg_shared_utility swg_shared_utility_services swg_shared_skill_system swg_shared_game_data
    swg_shared_game_draft_schematic_group swg_shared_object_template swg_shared_foundation_core)
target_compile_features(swg_client_cui_managers PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_cui_managers PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
