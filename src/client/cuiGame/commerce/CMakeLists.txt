# swg_client_cui_commerce -- CuiAuctionManager: the user interface side of the commodities market (vendor / auction start,
# item retrieval, withdrawing, selling, the waiting message boxes).
# Top-level integration (after src/client/game/commerce, cuiGame/managers, cuiGame/text, userInterface):
#     add_subdirectory(src/client/cuiGame/commerce)
# The Game / GameNetwork neighbours are reached through AuctionManagerClient::Host (see AuctionManagerClientBinding, built by swg_client_cui_commerce_binding when
# the game core is on the tree).
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_commerce swg_client_cui_managers swg_client_cui_text swg_client_userinterface swg_client_ui swg_client_game_object
            swg_shared_network_messages_commerce swg_shared_message_dispatch swg_shared_unicode swg_shared_localization swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/cuiGame/commerce needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_cui_commerce STATIC
    CuiAuctionManager.cpp)
target_include_directories(swg_client_cui_commerce PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_cui_commerce PUBLIC
    swg_client_game_commerce swg_client_cui_managers swg_client_cui_text swg_client_userinterface swg_client_ui swg_client_game_object
    swg_shared_network_messages_commerce swg_shared_message_dispatch swg_shared_unicode swg_shared_localization swg_shared_foundation_core)
target_compile_features(swg_client_cui_commerce PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_cui_commerce PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

# the AuctionManagerClient::Host binding (source in src/client/game/commerce): needs the game core, the game network and the profanity filter
if(TARGET swg_client_game_core AND TARGET swg_client_game_game_network AND TARGET swg_shared_game_packaging)
    add_library(swg_client_cui_commerce_binding STATIC
        ${CMAKE_SOURCE_DIR}/src/client/game/commerce/AuctionManagerClientBinding.cpp)
    target_include_directories(swg_client_cui_commerce_binding PUBLIC ${CMAKE_SOURCE_DIR}/src/client/game/commerce)
    target_link_libraries(swg_client_cui_commerce_binding PUBLIC swg_client_cui_commerce swg_client_game_core swg_client_game_game_network swg_shared_game_packaging)
    target_compile_features(swg_client_cui_commerce_binding PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_client_cui_commerce_binding PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
