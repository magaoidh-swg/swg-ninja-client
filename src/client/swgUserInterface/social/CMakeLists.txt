# swg_client_cui_social -- the mail, group and group loot screens: SwgCuiPersistentMessageBrowser (the mail window), SwgCuiPersistentMessageComposer
# (the mail composition window), SwgCuiGroup (the group window), SwgCuiGroupLootLottery (+ ContainerFilter, IconCallback), the mail attachment list, the pure mail text rules and the
# seams to the neighbouring code (SocialHost).
#
# Integration (top level): add_subdirectory(src/client/swgUserInterface/social) in CMakeLists.txt after src/client/swgUserInterface/radar (and thereby after cuiGame/managers,
# cuiGame/overlays, swgUserInterface/chat, swgUserInterface/hud, swgUserInterface/containers/providers, game/objectSocial, game/core); add_subdirectory(social) to tests/CMakeLists.txt.
# SwgCuiMediatorFactorySetup calls SocialSetup::installMediators.
foreach(dep swg_client_cui_managers swg_client_cui_chat swg_client_cui_overlays swg_client_cui_icons swg_client_hud swg_client_toolbar swg_client_swgcui_container_providers swg_client_game_object_social swg_client_game_core
            swg_client_game_object swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/social needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_cui_social STATIC
    MailAttachmentList.cpp
    SocialHost.cpp
    SocialMailText.cpp
    SocialSetup.cpp
    SocialStringIds.cpp
    SwgCuiGroup.cpp
    SwgCuiGroupLootLottery.cpp
    SwgCuiPersistentMessageBrowser.cpp
    SwgCuiPersistentMessageComposer.cpp)
target_include_directories(swg_client_cui_social PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_social PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_social PUBLIC
    swg_client_cui_managers swg_client_cui_chat swg_client_cui_overlays swg_client_cui_icons swg_client_hud swg_client_toolbar swg_client_swgcui_container_providers swg_client_game_object_social swg_client_game_core
    swg_client_game_object swg_client_userinterface swg_client_ui_menu swg_client_ui_data swg_client_ui
    swg_shared_message_dispatch swg_shared_game_packaging swg_shared_localization swg_shared_unicode swg_shared_object swg_shared_network_messages swg_shared_utility
    swg_shared_foundation_core swg_shared_diagnostics)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_cui_social)
elseif(MSVC)
    target_compile_options(swg_client_cui_social PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
