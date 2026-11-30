# swg_client_swgcui_trade -- the secure trade window and the resource splitter:
#   SwgCuiTrade (SwgCuiTrade::Panel), SwgCuiContainerProviderTrade, SwgCuiResourceSplitter.
# Top-level integration (after src/client/swgUserInterface/containers/providers, src/client/cuiGame/overlays, src/client/game/structure and src/client/game/commerce):
#     add_subdirectory(src/client/swgUserInterface/trade)
# The neighbours that are not implemented yet (the inventory container / info of the panel, the resource type label, the trade range) are reached through SwgCuiTradeHost.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_swgcui_container_providers swg_client_cui_icons swg_client_cui_managers swg_client_cui_overlays swg_client_cui_text swg_client_game_commerce
            swg_client_game_command swg_client_game_object swg_client_game_structure swg_client_userinterface swg_client_ui swg_client_ui_data swg_shared_object
            swg_shared_message_dispatch swg_shared_foundation_core swg_shared_unicode)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/trade needs ${dep}: add the src/shared subdirectories, src/client and the cuiGame / container provider packages first")
    endif()
endforeach()

add_library(swg_client_swgcui_trade STATIC
    SwgCuiContainerProviderTrade.cpp
    SwgCuiResourceSplitter.cpp
    SwgCuiTrade.cpp
    SwgCuiTradeHost.cpp
    SwgCuiTradePanel.cpp
    SwgCuiTradeSetup.cpp)
target_include_directories(swg_client_swgcui_trade PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_swgcui_trade PUBLIC
    swg_client_swgcui_container_providers swg_client_cui_icons swg_client_cui_managers swg_client_cui_overlays swg_client_cui_text swg_client_game_commerce
    swg_client_game_command swg_client_game_object swg_client_game_structure swg_client_userinterface swg_client_ui swg_client_ui_data swg_shared_object
    swg_shared_message_dispatch swg_shared_foundation_core swg_shared_unicode)
target_compile_features(swg_client_swgcui_trade PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_swgcui_trade PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
