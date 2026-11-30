# swg_client_swgcui_service -- the help screens:
#   SwgCuiService with its pages TicketList, TicketList::AddComment, KnownIssues, KnowledgeBase and
#   HowToSearch, SwgCuiTicketSubmission with NewTicket and Instructions, SwgCuiHarassmentReport,
#   SwgCuiHarassmentMessage, SwgCuiHolocron, the mediator registrations (SwgCuiServiceSetup) and the host seam (ServiceHost: the action manager, the
#   player's name, the network, the config file and the tree widget the UI library does not have).
# Top-level integration (after src/client/cuiGame/service, cuiGame/text + overlays + managers, game/community + command, userInterface, ui, uiData, uiMenu and the shared libraries):
#     add_subdirectory(src/client/swgUserInterface/service)
# SwgCuiMediatorFactorySetup calls SwgCuiServiceSetup::installMediators.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_cui_service swg_client_cui_text swg_client_cui_overlays swg_client_game_community swg_client_game_command swg_client_userinterface swg_client_ui
            swg_client_ui_data swg_client_ui_menu swg_shared_network_messages_world swg_shared_network_messages_commerce swg_shared_message_dispatch swg_shared_residual
            swg_shared_math swg_shared_unicode swg_shared_localization swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/service needs ${dep}: add the src/shared subdirectories, src/client, cuiGame/service and the cuiGame / game packages first")
    endif()
endforeach()

add_library(swg_client_swgcui_service STATIC
    ServiceHost.cpp
    ServiceUiUtil.cpp
    SwgCuiHarassmentMessage.cpp
    SwgCuiHarassmentReport.cpp
    SwgCuiHolocron.cpp
    SwgCuiService.cpp
    SwgCuiServiceSetup.cpp
    SwgCuiTicketSubmission.cpp)
target_include_directories(swg_client_swgcui_service PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_swgcui_service PUBLIC cxx_std_17)
target_link_libraries(swg_client_swgcui_service PUBLIC
    swg_client_cui_service swg_client_cui_text swg_client_cui_overlays swg_client_game_community swg_client_game_command swg_client_userinterface swg_client_ui_menu
    swg_client_ui_data swg_client_ui swg_shared_network_messages_world swg_shared_network_messages_commerce swg_shared_message_dispatch swg_shared_residual swg_shared_math
    swg_shared_unicode swg_shared_localization swg_shared_foundation_core)
if(MSVC)
    target_compile_options(swg_client_swgcui_service PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
