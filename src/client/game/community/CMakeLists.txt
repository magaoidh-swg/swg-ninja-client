# swg_client_game_community -- clientGame's community managers: CommunityManager (friend / ignore lists), ClientTextManager (chat colours),
# CustomerServiceManager (tickets), MatchMakingManager (+ MatchMakingId / MatchMakingResult) and ProsePackageManagerClient, plus the StringId tables they use
# (CuiStringIdsCustomerService, CuiStringIdsCommunity).
#
# Top-level integration (after src/shared/network [-> messages/commerce], unicode, localization, messageDispatch, utility, utility/services, game/packaging, math):
#     add_subdirectory(src/client/game/community)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_client_game_community CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_CGM_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_CGM_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_CGM_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)
    add_subdirectory(${SWG_CGM_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_math)
    add_subdirectory(${SWG_CGM_ROOT}/src/shared/math ${CMAKE_BINARY_DIR}/src_shared_math)
endif()
if(NOT TARGET swg_shared_unicode)
    add_subdirectory(${SWG_CGM_ROOT}/src/shared/unicode ${CMAKE_BINARY_DIR}/src_shared_unicode)
endif()
if(NOT TARGET swg_shared_localization)
    add_subdirectory(${SWG_CGM_ROOT}/src/shared/localization ${CMAKE_BINARY_DIR}/src_shared_localization)
endif()
if(NOT TARGET swg_shared_network_messages)   # also brings swg_shared_archive and (messages/commerce) swg_shared_network_messages_commerce
    add_subdirectory(${SWG_CGM_ROOT}/src/shared/network ${CMAKE_BINARY_DIR}/src_shared_network)
endif()
if(NOT TARGET swg_shared_message_dispatch)
    add_subdirectory(${SWG_CGM_ROOT}/src/shared/messageDispatch ${CMAKE_BINARY_DIR}/src_shared_messageDispatch)
endif()
if(NOT TARGET swg_shared_utility)
    add_subdirectory(${SWG_CGM_ROOT}/src/shared/utility ${CMAKE_BINARY_DIR}/src_shared_utility)
endif()
if(NOT TARGET swg_shared_utility_services)   # IffWriter, FileName, CurrentUserOptionManager
    add_subdirectory(${SWG_CGM_ROOT}/src/shared/utility/services ${CMAKE_BINARY_DIR}/src_shared_utility_services)
endif()
if(NOT TARGET swg_shared_diagnostics)
    add_subdirectory(${SWG_CGM_ROOT}/src/shared/diagnostics ${CMAKE_BINARY_DIR}/src_shared_diagnostics)
endif()
if(NOT TARGET swg_shared_game_packaging)
    add_subdirectory(${SWG_CGM_ROOT}/src/shared/game/packaging ${CMAKE_BINARY_DIR}/src_shared_game_packaging)
endif()

add_library(swg_client_game_community STATIC
    CuiStringIdsCustomerService.cpp
    CuiStringIdsCommunity.cpp
    ProsePackageManagerClient.cpp
    ClientTextManager.cpp
    CommunityManager.cpp
    CustomerServiceManager.cpp
    MatchMakingId.cpp
    MatchMakingCharacterPreferenceId.cpp
    MatchMakingManager.cpp)
target_include_directories(swg_client_game_community PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_game_community PUBLIC
    swg_shared_network_messages_commerce swg_shared_network_messages swg_shared_message_dispatch swg_shared_localization swg_shared_unicode
    swg_shared_utility swg_shared_utility_services swg_shared_game_packaging swg_shared_math swg_shared_diagnostics swg_shared_foundation_core)
target_compile_features(swg_client_game_community PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_community PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
