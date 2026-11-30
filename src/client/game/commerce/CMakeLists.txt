# swg_client_game_commerce -- clientGame's commerce managers: AuctionManagerClient (+ Data, Listener, History, the shared AuctionManager::separateLocation)
# and ClientSecureTradeManager, plus the StringId tables they use (CuiStringIdsAuction, CuiStringIdsTrade).
#
# Top-level integration (after src/shared/network [-> messages/commerce], unicode, localization, messageDispatch, object, random, diagnostics):
#     add_subdirectory(src/client/game/commerce)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_network_messages swg_shared_network_messages_commerce swg_shared_message_dispatch swg_shared_localization swg_shared_unicode
            swg_shared_random swg_shared_object swg_shared_diagnostics swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/commerce needs ${dep}: add the src/shared libraries first")
    endif()
endforeach()

add_library(swg_client_game_commerce STATIC
    CuiStringIdsAuction.cpp
    CuiStringIdsTrade.cpp
    AuctionManager.cpp
    AuctionManagerClientData.cpp
    AuctionManagerClientHistory.cpp
    AuctionManagerClient.cpp
    AuctionManagerClientListener.cpp
    ClientSecureTradeManager.cpp)
target_include_directories(swg_client_game_commerce PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_commerce PUBLIC
    swg_shared_network_messages_commerce swg_shared_network_messages swg_shared_message_dispatch swg_shared_localization swg_shared_unicode
    swg_shared_random swg_shared_object swg_shared_diagnostics swg_shared_foundation_core)
target_compile_features(swg_client_game_commerce PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_commerce PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
