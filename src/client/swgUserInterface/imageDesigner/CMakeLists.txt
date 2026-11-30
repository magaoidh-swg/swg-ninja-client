# swg_client_swgcui_image_designer -- the image designer windows:
#   SwgCuiImageDesignerDesigner, SwgCuiImageDesignerRecipient, the PlayerCreatureController image design message transceivers, the
#   CuiStringIdsImageDesigner ids and the host seam.  The designer window derives from SwgCuiAvatarCustomizationBase (swgUserInterface/login/creation).
# Top-level integration (after src/client/game/imageDesigner, swgUserInterface/containers/providers, cuiGame/managers + overlays + dialogs, game/community, shared/network):
#     add_subdirectory(src/client/swgUserInterface/imageDesigner)   (after swgUserInterface/login/creation)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_image_designer swg_client_swgcui_creation swg_client_swgcui_container_providers swg_client_cui_managers swg_client_cui_overlays swg_client_cui_dialogs swg_client_game_community
            swg_client_game_object swg_client_userinterface swg_client_ui swg_client_ui_data swg_shared_object swg_shared_game_customization swg_shared_game_packaging
            swg_shared_game_data swg_shared_skill_system swg_shared_network_messages swg_shared_network_messages_world swg_shared_message_dispatch swg_shared_foundation_core
            swg_shared_unicode swg_shared_localization)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/imageDesigner needs ${dep}: add the src/shared subdirectories, src/client and the cuiGame / game packages first")
    endif()
endforeach()

add_library(swg_client_swgcui_image_designer STATIC
    CuiStringIdsImageDesigner.cpp
    ImageDesignerCommon.cpp
    ImageDesignerMessages.cpp
    SwgCuiImageDesignerDesigner.cpp
    SwgCuiImageDesignerHost.cpp
    SwgCuiImageDesignerRecipient.cpp
    SwgCuiImageDesignerSetup.cpp)
target_include_directories(swg_client_swgcui_image_designer PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_swgcui_image_designer PUBLIC
    swg_client_game_image_designer swg_client_swgcui_creation swg_client_swgcui_container_providers swg_client_cui_managers swg_client_cui_overlays swg_client_cui_dialogs swg_client_game_community
    swg_client_game_object swg_client_userinterface swg_client_ui swg_client_ui_data swg_shared_object swg_shared_game_customization swg_shared_game_packaging
    swg_shared_game_data swg_shared_skill_system swg_shared_network_messages swg_shared_network_messages_world swg_shared_message_dispatch swg_shared_foundation_core
    swg_shared_unicode swg_shared_localization)
target_compile_features(swg_client_swgcui_image_designer PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_swgcui_image_designer PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
