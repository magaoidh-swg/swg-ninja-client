# swg_client_swgcui_auction -- the bazaar and vendor windows.
#   SwgCuiAuctionListBase, SwgCuiAuctionList, SwgCuiAuctionFilter, SwgCuiAuctionPaneTableModel and the column tables;
#   SwgCuiAuctionListPane with its popup helpers, SwgCuiAuctionListView and the type tree builder;
#   SwgCuiAuctionBid, SwgCuiAuctionBuy, SwgCuiAuctionDetails, SwgCuiAuctionSell,
#   SwgCuiVendor, SwgCuiVendorSetPrice and their registrations.
# Top-level integration (after cuiGame/commerce, cuiGame/overlays, cuiGame/dialogs, uiData, uiMenu, cuiWidgets3d, swgUserInterface/inventory + examine +
# containers/providers, cuiGame/settings, game/datapad, game/community; before swgUserInterface/core):
#     add_subdirectory(src/client/swgUserInterface/auction)
# The UITreeView of the type filter is reached through SwgCuiAuctionHost; the list pane is created by SwgCuiAuctionHost::createListPane.
cmake_minimum_required(VERSION 3.16)

set(SWG_AUCTION_DEPS swg_client_cui_commerce swg_client_cui_dialogs swg_client_cui_overlays swg_client_cui_managers swg_client_game_commerce swg_client_userinterface swg_client_ui
    swg_client_ui_data swg_client_ui_menu swg_client_game_object swg_shared_message_dispatch swg_shared_foundation_core swg_shared_unicode
    swg_client_cui_widgets3d swg_client_inventory swg_client_examine swg_client_swgcui_container_providers swg_client_cui_icons swg_client_cui_settings
    swg_client_game_datapad swg_client_game_community swg_client_cui_text)
foreach(dep ${SWG_AUCTION_DEPS})
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/auction needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_swgcui_auction STATIC
    SwgCuiAuctionBid.cpp
    SwgCuiAuctionBuy.cpp
    SwgCuiAuctionDetails.cpp
    SwgCuiAuctionHost.cpp
    SwgCuiAuctionFilter.cpp
    SwgCuiAuctionList.cpp
    SwgCuiAuctionListBase.cpp
    SwgCuiAuctionListPane.cpp
    SwgCuiAuctionListView.cpp
    SwgCuiAuctionTypeTreeBuilder.cpp
    SwgCuiAuctionPaneTableModel.cpp
    SwgCuiAuctionSell.cpp
    SwgCuiAuctionSetup.cpp
    SwgCuiAuctionTransactionsSetup.cpp
    SwgCuiVendor.cpp
    SwgCuiVendorSetPrice.cpp)
target_include_directories(swg_client_swgcui_auction PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_swgcui_auction PUBLIC ${SWG_AUCTION_DEPS})
target_compile_features(swg_client_swgcui_auction PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_swgcui_auction PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
