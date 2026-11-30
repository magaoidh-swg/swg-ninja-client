# swg_client_game_datapad -- clientGame data managers of the datapad / planet map / quest journal / region / object attribute / mood family:
#   PlanetMapManagerClient, QuestJournalManager, ClientRegionManager (+ ClientRegionSphere), ObjectAttributeManager, MoodManagerClient.
# Top-level integration (after src/client and src/client/game/crafting):  add_subdirectory(src/client/game/datapad)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_client_game_datapad CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

foreach(dep swg_shared_game_data swg_shared_localization swg_shared_random swg_shared_unicode swg_shared_math swg_shared_utility
            swg_shared_foundation_core swg_shared_foundation swg_shared_message_dispatch swg_shared_game_packaging swg_shared_network_messages swg_shared_network_messages_commerce swg_shared_game_packaging swg_shared_object swg_client_game_object)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/game/datapad needs ${dep}: add the src/shared subdirectories and src/client first")
    endif()
endforeach()

add_library(swg_client_game_datapad STATIC
    ClientRegionManager.cpp
    DatapadExternals.cpp
    MoodManagerClient.cpp
    ObjectAttributeManager.cpp
    PlanetMapManagerClient.cpp
    QuestJournalManager.cpp)
target_include_directories(swg_client_game_datapad PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# ObjectAttributeManager::populateMergedAttributes / formatDebugInfo read ClientMissionObject (objectSocial) and the colour codes of ClientTextManager (community)
target_link_libraries(swg_client_game_datapad PUBLIC swg_client_game_object swg_client_game_object_social swg_client_game_community swg_shared_game_data swg_shared_localization swg_shared_random swg_shared_unicode
                      swg_shared_math swg_shared_message_dispatch swg_shared_game_packaging swg_shared_network_messages swg_shared_network_messages_commerce swg_shared_object swg_shared_utility swg_shared_foundation_core
                      swg_shared_foundation)
target_compile_features(swg_client_game_datapad PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_game_datapad PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
endif()
