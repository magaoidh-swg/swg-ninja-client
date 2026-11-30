# swg_client_swgcui_resource -- survey, sampling and harvesters:
#   SwgCuiSurvey (the survey window), CuiSurveyManager (the survey / core sample requests), SwgCuiResourceExtraction
#   with its Hopper, Quantity and SetResource pages, their table models
#   (hopper, set resource), CuiResourceManager (the harvester state the pages share), the harvester string ids
#   (SwgCuiResourceStringIds) and the factory registrations / HUD hooks (SwgCuiResourceSetup).
# Top-level integration (after src/client/swgUserInterface/crafting + craftingResult, cuiWidgets3d, cuiWidgets/groundRadar, swgUserInterface/toolbar + hud, cuiGame/managers +
# dialogs + icons, game/structure + resource + crafting + command, shared/network/messages/commerce + controller):
#     add_subdirectory(src/client/swgUserInterface/resource)
# The neighbours outside this library (the resource tree widget UITreeView, the controller message of the empty hopper request) are reached through SwgCuiResourceHost;
# the strobe widgets (UIRunner) through CraftWidgets / CraftResultHost of swg_client_crafting_result.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_crafting swg_client_crafting_result swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_hud swg_client_toolbar swg_client_cui_managers
            swg_client_cui_icons swg_client_cui_dialogs swg_client_cui_widgets3d swg_client_cui_widget_ground_radar swg_client_game_core swg_client_game_command swg_client_game_object
            swg_client_game_structure swg_client_game_resource swg_client_game_crafting swg_client_graphics_core swg_shared_game_resource swg_shared_network_controller_payloads
            swg_shared_network_messages_commerce swg_shared_message_dispatch swg_shared_unicode swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/resource needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_swgcui_resource STATIC
    CuiResourceManager.cpp
    CuiSurveyManager.cpp
    SwgCuiResourceExtraction.cpp
    SwgCuiResourceExtraction_Hopper.cpp
    SwgCuiResourceExtraction_HopperTableModel.cpp
    SwgCuiResourceExtraction_Quantity.cpp
    SwgCuiResourceExtraction_SetResource.cpp
    SwgCuiResourceExtraction_SetResourceTableModel.cpp
    SwgCuiResourceHost.cpp
    SwgCuiResourceSetup.cpp
    SwgCuiResourceStringIds.cpp
    SwgCuiSurvey.cpp)
target_include_directories(swg_client_swgcui_resource PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_swgcui_resource PUBLIC cxx_std_17)
target_link_libraries(swg_client_swgcui_resource PUBLIC
    swg_client_crafting swg_client_crafting_result swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_hud swg_client_toolbar swg_client_cui_managers
    swg_client_cui_icons swg_client_cui_dialogs swg_client_cui_widgets3d swg_client_cui_widget_ground_radar swg_client_game_core swg_client_game_command swg_client_game_object
    swg_client_game_structure swg_client_game_resource swg_client_game_crafting swg_client_graphics_core swg_shared_game_resource swg_shared_network_controller_payloads
    swg_shared_network_messages_commerce swg_shared_message_dispatch swg_shared_unicode swg_shared_foundation_core)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_swgcui_resource)
elseif(MSVC)
    target_compile_options(swg_client_swgcui_resource PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
