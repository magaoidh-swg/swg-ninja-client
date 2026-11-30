# swg_client_inventory -- the inventory screens: SwgCuiInventory, SwgCuiInventoryContainer (its Icons and Details
# views and the details table model), SwgCuiAttachmentList, the "ui" StringIds they use and the seams to the neighbouring code (InventoryHost).
foreach(dep swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_hud swg_client_cui_icons swg_client_swgcui_container_providers swg_client_cui_managers
            swg_client_cui_text swg_client_game_object swg_client_game_world swg_client_game_game_network swg_client_game_object_social swg_shared_object
            swg_shared_message_dispatch swg_shared_localization swg_shared_game_packaging swg_shared_game_object_template swg_shared_network_messages)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/inventory needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_inventory STATIC
    InventoryHost.cpp
    InventorySetup.cpp
    InventoryStringIds.cpp
    SwgCuiAttachmentList.cpp
    SwgCuiInventory.cpp
    SwgCuiInventoryContainer.cpp
    SwgCuiInventoryContainerDetails.cpp
    SwgCuiInventoryContainerDetailsTableModel.cpp
    SwgCuiInventoryContainerIcons.cpp)
target_include_directories(swg_client_inventory PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_inventory PUBLIC cxx_std_17)
target_link_libraries(swg_client_inventory PUBLIC
    swg_client_hud swg_client_toolbar swg_client_cui_icons swg_client_swgcui_container_providers swg_client_cui_managers swg_client_cui_text swg_client_userinterface swg_client_ui_data
    swg_client_ui swg_client_game_object swg_client_game_world swg_client_game_game_network swg_client_game_object_social swg_shared_object swg_shared_message_dispatch
    swg_shared_localization swg_shared_game_packaging swg_shared_game_object_template swg_shared_network_messages swg_shared_unicode swg_shared_utility_services
    swg_shared_foundation_core)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_inventory)
elseif(MSVC)
    target_compile_options(swg_client_inventory PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
