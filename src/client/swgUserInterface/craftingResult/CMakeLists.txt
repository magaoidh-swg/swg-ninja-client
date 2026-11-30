# swg_client_crafting_result -- the second half of a crafting session:
#   SwgCuiCraftExperiment with SwgCuiCraftExperiment::Attrib, SwgCuiCraftCustomize,
#   SwgCuiCraftOption, SwgCuiCraftSummary, the factory registration of the four mediators (CraftingResultSetup),
#   the seams to the other parts of the client (CraftResultHost: CuiCraftManager, the UIRunner / UIColorEffector widgets, the 3D object list
#   viewer, the colour picker, the message boxes), the CuiCraftManager message types (CraftResultMessages.h, namespace CraftMessages) and the UIRunner / colour helpers (CraftWidgets).
# Top-level integration (after src/client/swgUserInterface/examine, which provides SwgCuiInventoryInfo and ExamineHost, and src/client/cuiGame/overlays):
#     add_subdirectory(src/client/swgUserInterface/craftingResult)
#     add_subdirectory(craftingResult)        (tests/CMakeLists.txt)
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_examine swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu swg_client_cui_managers swg_client_cui_text swg_client_cui_overlays swg_client_cui_dialogs
            swg_client_game_crafting swg_client_game_manufacture swg_client_game_object swg_shared_game_resource swg_shared_message_dispatch swg_shared_localization
            swg_shared_object swg_shared_math swg_shared_unicode swg_shared_utility swg_shared_foundation_core)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/craftingResult needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_crafting_result STATIC
    CraftResultMessages.cpp
    CraftResultHost.cpp
    CraftResultManagerHost.cpp
    CraftWidgets.cpp
    CraftingResultSetup.cpp
    SwgCuiCraftCustomize.cpp
    SwgCuiCraftExperiment.cpp
    SwgCuiCraftExperimentAttrib.cpp
    SwgCuiCraftOption.cpp
    SwgCuiCraftSummary.cpp)
target_include_directories(swg_client_crafting_result PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_crafting_result PUBLIC cxx_std_17)
target_link_libraries(swg_client_crafting_result PUBLIC
    swg_client_examine swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu swg_client_cui_managers swg_client_cui_text swg_client_cui_overlays swg_client_cui_dialogs
    swg_client_game_crafting swg_client_game_manufacture swg_client_game_object swg_shared_game_resource swg_shared_message_dispatch swg_shared_localization
    swg_shared_object swg_shared_math swg_shared_unicode swg_shared_utility swg_shared_foundation_core)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_crafting_result)
elseif(MSVC)
    target_compile_options(swg_client_crafting_result PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
