# swgUserInterface/login/creation: the character creation flow.
#   SwgCuiAvatarCreation (species / gender with the 3D preview), SwgCuiAvatarCustomizationBase (groups, morph sliders, hair, colour pickers), SwgCuiAvatarCustomize2,
#   SwgCuiCreditsData (credits.iff lines) and SwgCuiCustomizationHost (the seams to the viewer / object / customization group classes other packages own).
#   SwgCuiAvatarCreationHelper (the creature pool, ClientCreateCharacter, random names, the create / failed replies), SwgCuiAvatarSetupProf (profession), SwgCuiAvatarLocation2
#   (starting location), SwgCuiAvatarSummary (name, biography, Create), SwgCuiBiographyEdit (the administrator's biography editor) and SwgCuiCreationHost (the seams to the
#   creature / viewer / audio / config classes other packages own).
foreach(dep swg_client_swgcui_login swg_client_toolbar swg_client_ui_menu swg_client_ui_data swg_client_ui swg_client_userinterface swg_shared_network_messages_world
            swg_shared_message_dispatch swg_shared_localization swg_shared_unicode swg_shared_foundation
            swg_client_cui_dialogs swg_shared_game_customization swg_shared_customization_data swg_shared_random swg_shared_utility)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/login/creation needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_swgcui_creation STATIC
    CreationCustomizationBindings.cpp
    CuiCharacterHairManager.cpp
    SwgCuiAvatarCreation.cpp
    SwgCuiAvatarCreationHelper.cpp
    SwgCuiAvatarCustomizationBase.cpp
    SwgCuiAvatarCustomize2.cpp
    SwgCuiAvatarLocation2.cpp
    SwgCuiAvatarSetupProf.cpp
    SwgCuiAvatarSummary.cpp
    SwgCuiBiographyEdit.cpp
    SwgCuiCreationHost.cpp
    SwgCuiCreationSetup.cpp
    SwgCuiCreationUtil.cpp
    SwgCuiCreditsData.cpp
    SwgCuiCustomizationHost.cpp)
target_include_directories(swg_client_swgcui_creation PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_swgcui_creation PUBLIC cxx_std_17)
target_link_libraries(swg_client_swgcui_creation PUBLIC swg_client_swgcui_login swg_client_toolbar swg_client_ui_menu swg_client_ui_data swg_client_ui swg_client_userinterface
    swg_shared_network_messages_world swg_shared_message_dispatch swg_shared_localization swg_shared_unicode swg_shared_foundation
    swg_client_cui_dialogs swg_shared_game_customization swg_shared_customization_data swg_shared_random swg_shared_utility)
target_link_libraries(swg_client_swgcui_creation PUBLIC swg_client_game_image_designer swg_client_game_object swg_client_graphics_core)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_swgcui_creation)
elseif(MSVC)
    target_compile_options(swg_client_swgcui_creation PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

# Production data bindings are separate so independent UI tests do not acquire game-object dependencies.
add_library(swg_client_creation_player_bindings STATIC CreationPlayerBindings.cpp)
target_include_directories(swg_client_creation_player_bindings PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_creation_player_bindings PUBLIC swg_client_swgcui_creation swg_client_game_object swg_client_cui_managers swg_shared_game_player
    swg_client_game_camera)   # ConfigClientGame::getAdminEnabled for SwgCuiCreationHost::isAdminEnabled
swg_target_warnings(swg_client_creation_player_bindings)

add_library(swg_client_creation_network_bindings STATIC CreationNetworkBindings.cpp)
target_include_directories(swg_client_creation_network_bindings PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_creation_network_bindings PUBLIC swg_client_swgcui_creation swg_shared_object)
swg_target_warnings(swg_client_creation_network_bindings)

add_library(swg_client_creation_presentation_bindings STATIC
    CuiAvatarCreationEmotes.cpp PlanetInfoManagerClient.cpp CreationPresentationBindings.cpp)
target_include_directories(swg_client_creation_presentation_bindings PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_creation_presentation_bindings PUBLIC swg_client_swgcui_creation swg_client_cui_overlays swg_shared_object_dynamics swg_client_game_object)
swg_target_warnings(swg_client_creation_presentation_bindings)
