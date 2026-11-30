# swg_client_swgcui_structure -- the structure windows: SwgCuiStructurePlacement (the placement mode of a deed:
# the overhead StructurePlacementCamera of src/client/game/structure/placement, rotation, the placeStructure command), SwgCuiPermissionList (admin / entry / ban / hopper
# lists), the SwgCuiStructureHost seams and SwgCuiStructureSetup (the "StructurePlacement" registration and the follow-ups of EnterStructurePlacementModeMessage and
# PermissionListCreateMessage).
#
# Integration (top level, after src/client/game/structure/placement, swgUserInterface/toolbar + hud, cuiGame/managers, cuiGame/dialogs, shared/game/data and the
# message libraries):
#     add_subdirectory(src/client/swgUserInterface/structure)
# and SwgCuiMediatorFactorySetup::install calls SwgCuiStructureSetup::installMediators().
cmake_minimum_required(VERSION 3.16)

set(SWG_STRUCTURE_UI_DEPS swg_client_game_structure_placement swg_client_game_structure swg_client_hud swg_client_toolbar swg_client_cui_managers swg_client_cui_dialogs
    swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu swg_shared_network_messages_commerce swg_shared_network_messages_world
    swg_shared_message_dispatch swg_shared_lot_manager swg_shared_object swg_shared_localization swg_shared_unicode swg_shared_foundation_core)
foreach(dep ${SWG_STRUCTURE_UI_DEPS})
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/swgUserInterface/structure needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_swgcui_structure STATIC
    SwgCuiPermissionList.cpp
    SwgCuiStructureHost.cpp
    SwgCuiStructurePlacement.cpp
    SwgCuiStructureSetup.cpp)
target_include_directories(swg_client_swgcui_structure PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_swgcui_structure PUBLIC ${SWG_STRUCTURE_UI_DEPS})
target_compile_features(swg_client_swgcui_structure PUBLIC cxx_std_17)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_swgcui_structure)
elseif(MSVC)
    target_compile_options(swg_client_swgcui_structure PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

# the host services answered by the reconstructed Game / GroundScene (SwgCuiStructureBindings::install)
if(TARGET swg_client_game_core)
    add_library(swg_client_swgcui_structure_bindings STATIC SwgCuiStructureBindings.cpp)
    target_include_directories(swg_client_swgcui_structure_bindings PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_client_swgcui_structure_bindings PUBLIC swg_client_swgcui_structure swg_client_game_core)
    target_compile_features(swg_client_swgcui_structure_bindings PUBLIC cxx_std_17)
    if(COMMAND swg_target_warnings)
        swg_target_warnings(swg_client_swgcui_structure_bindings)
    elseif(MSVC)
        target_compile_options(swg_client_swgcui_structure_bindings PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
