# swg_client_crafting -- the first part of the crafting session screens: SwgCuiCraftDraft (the draft schematic tree),
# SwgCuiCraftAssembly (+ ContainerFilter, ContainerFilter::IconCallback, ProviderFilter: the ingredient slots), SwgCuiCraftAssemblyDialogOption, SwgCuiContainerProviderDraft, the
# slot matching of CuiCraftManager (CraftSlotMatch) and the seams to the neighbouring libraries (CraftingHost, CraftMessages).
foreach(dep swg_client_inventory swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu swg_client_cui_icons swg_client_swgcui_container_providers
            swg_client_cui_managers swg_client_game_object swg_client_game_crafting swg_client_game_manufacture swg_client_game_structure swg_shared_object swg_shared_object_template
            swg_shared_message_dispatch swg_shared_localization swg_shared_random swg_shared_game_resource swg_shared_container swg_client_game_resource)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/crafting needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_crafting STATIC
    CraftSlotMatch.cpp
    CraftingHost.cpp
    CraftingManagerHost.cpp
    CraftingSetup.cpp
    CraftingStringIds.cpp
    SwgCuiContainerProviderDraft.cpp
    SwgCuiCraftAssembly.cpp
    SwgCuiCraftAssemblyDialogOption.cpp
    SwgCuiCraftDraft.cpp)
target_include_directories(swg_client_crafting PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_crafting PUBLIC cxx_std_17)
target_link_libraries(swg_client_crafting PUBLIC
    swg_client_inventory swg_client_swgcui_container_providers swg_client_cui_icons swg_client_cui_managers swg_client_userinterface swg_client_ui_data swg_client_ui_menu swg_client_ui
    swg_client_game_object swg_client_game_crafting swg_client_game_manufacture swg_client_game_structure swg_shared_object swg_shared_object_template swg_shared_message_dispatch
    swg_shared_localization swg_shared_random swg_shared_game_resource swg_shared_container swg_shared_unicode swg_shared_foundation_core swg_client_game_resource)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_crafting)
elseif(MSVC)
    target_compile_options(swg_client_crafting PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
