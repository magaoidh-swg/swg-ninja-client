# Commerce / customer-service / survey / consent network messages (auction, trade, map locations, tickets, survey, consent).
# Wired from src/shared/network/CMakeLists.txt:  add_subdirectory(messages/commerce)
# Requires swg_shared_network_messages (GameNetworkMessage) and swg_shared_archive.
add_library(swg_shared_network_messages_commerce STATIC
    CommerceTypes.cpp
    AuctionMessages.cpp)
target_include_directories(swg_shared_network_messages_commerce PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_network_messages_commerce PUBLIC swg_shared_network_messages swg_shared_archive)
target_compile_features(swg_shared_network_messages_commerce PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_network_messages_commerce PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
endif()
