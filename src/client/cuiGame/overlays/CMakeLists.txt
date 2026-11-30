# swg_client_cui_overlays -- the world overlays of the clientUserInterface: CuiObjectTextManager (names over heads), CuiChatBubbleManager with
# its BubbleStack and CuiUtils, CuiSocialsManager
# CuiSocialsParser, CuiAnimationManager and CuiConsent, CuiConsentManager and the StringId tables inside those ranges.
#
# Top-level integration (after src/client/ui, src/client/userInterface, src/client/cuiGame/text and the shared libraries named below):
#     add_subdirectory(src/client/cuiGame/overlays)
# The neighbours (game objects, the Game singleton, the camera, collision, CuiPreferences, the text manager, the command queue) are reached through
# CuiOverlayHost (CuiOverlayHost.h); the executable installs a host that forwards to them, until then the default host logs UNIMPLEMENTED.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_ui swg_client_userinterface swg_client_cui_text swg_shared_localization swg_shared_unicode swg_shared_math swg_shared_game_data
            swg_shared_message_dispatch swg_shared_command_parser swg_shared_diagnostics swg_client_game_object swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/cuiGame/overlays needs ${dep}: add the src/shared subdirectories, src/client/ui, src/client/userInterface and src/client/cuiGame/text first")
    endif()
endforeach()

add_library(swg_client_cui_overlays STATIC
    CuiAnimationManager.cpp
    CuiChatBubbleManager.cpp
    CuiConsent.cpp
    CuiConsentManager.cpp
    CuiDamageManager.cpp
    CuiObjectTextManager.cpp
    CuiOverlayExternals.cpp
    CuiOverlayHost.cpp
    CuiSocialsManager.cpp
    CuiSocialsParser.cpp
    CuiStringIdsOverlays.cpp
    CuiStringIdsWho.cpp
    CuiTextManager.cpp
    CuiUtils.cpp)
target_include_directories(swg_client_cui_overlays PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_overlays PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_overlays PUBLIC
    swg_client_game_game_network swg_shared_network_messages_commerce   # CuiOverlayHost::sendConsentResponse (ConsentResponseMessage, GameNetwork::send)
    swg_client_ui swg_client_userinterface swg_client_cui_text swg_shared_localization swg_shared_unicode swg_shared_math swg_shared_game_data
    swg_shared_message_dispatch swg_shared_command_parser swg_shared_diagnostics swg_client_game_object swg_shared_foundation_core)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_cui_overlays)
elseif(MSVC)
    target_compile_options(swg_client_cui_overlays PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
