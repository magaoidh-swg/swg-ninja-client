# swg_client_swgcui_container_providers -- the swgClientUserInterface container providers:
#   SwgCuiContainerProvider, SwgCuiContainerProviderDefault, SwgCuiContainerProviderPoi,
#   SwgCuiContainerProviderFilter and SwgCuiInventoryContainerFilter, plus the ContainerInterface wrappers they use.
# Top-level integration (after src/client, src/client/cuiGame/managers):
#     add_subdirectory(src/client/swgUserInterface/containers/providers)
# The neighbours (Game, CuiInventoryState, the UI sound) are reached through SwgCuiProviderHost.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_cui_managers swg_client_userinterface swg_client_game_object swg_shared_object swg_shared_container swg_shared_message_dispatch
            swg_shared_foundation_core swg_shared_unicode)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/containers/providers needs ${dep}: add the src/shared subdirectories, src/client and src/client/cuiGame/managers first")
    endif()
endforeach()

add_library(swg_client_swgcui_container_providers STATIC
    SwgCuiContainerInterface.cpp
    SwgCuiContainerProvider.cpp
    SwgCuiContainerProviderDefault.cpp
    SwgCuiContainerProviderPoi.cpp
    SwgCuiInventoryContainerFilter.cpp
    SwgCuiProviderHost.cpp)
target_include_directories(swg_client_swgcui_container_providers PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_swgcui_container_providers PUBLIC
    swg_client_cui_managers swg_client_userinterface swg_client_game_object swg_shared_object swg_shared_container swg_shared_message_dispatch
    swg_shared_foundation_core swg_shared_unicode)
target_compile_features(swg_client_swgcui_container_providers PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_swgcui_container_providers PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
