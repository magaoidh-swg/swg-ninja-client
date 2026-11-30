# swg_client_cui_widgets3d_bindings: the CUI 3D object widgets bound to the viewer interfaces of the SwgCui screens
# (cuiGame/icons, inventory, examine, crafting, craftingResult, trade, mission) and to the CuiIconHost / SwgCuiProviderHost / SwgCuiCoreHost seams; see
# CuiWidgets3dBindings.h.  The executable calls CuiWidgets3dBindings::install() before CuiManager::install.
# Integration (top level): add_subdirectory(src/client/cuiWidgets3d/bindings) after src/client/swgUserInterface/core (it needs the screen libraries).
foreach(dep swg_client_cui_widgets3d swg_client_swgcui_core swg_client_swgcui_container_providers swg_client_cui_icons swg_client_inventory swg_client_examine
            swg_client_crafting swg_client_crafting_result swg_client_swgcui_trade swg_client_cui_mission swg_client_swgcui_image_designer)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/cuiWidgets3d/bindings needs ${dep}: add it first")
    endif()
endforeach()

add_library(swg_client_cui_widgets3d_bindings STATIC CuiWidgets3dBindings.cpp CreationPreviewBindings.cpp)
target_include_directories(swg_client_cui_widgets3d_bindings PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_client_cui_widgets3d_bindings PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_widgets3d_bindings PUBLIC
    swg_client_cui_widgets3d swg_client_swgcui_core swg_client_swgcui_container_providers swg_client_cui_icons swg_client_inventory swg_client_examine
    swg_client_crafting swg_client_crafting_result swg_client_swgcui_trade swg_client_cui_mission swg_client_swgcui_creation
    swg_client_swgcui_image_designer)   # SwgCuiImageDesignerViewer (the recipient window's doll viewers)
# Game::getPlayerPath / Game::getPlayer for CuiInventoryState::host() when the game core library is part of the build
if(TARGET swg_client_game_core)
    target_link_libraries(swg_client_cui_widgets3d_bindings PUBLIC swg_client_game_core)
    target_compile_definitions(swg_client_cui_widgets3d_bindings PRIVATE SWG_CUI_WIDGETS3D_BIND_GAME=1)
endif()
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_cui_widgets3d_bindings)
elseif(MSVC)
    target_compile_options(swg_client_cui_widgets3d_bindings PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
