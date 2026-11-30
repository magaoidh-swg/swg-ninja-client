# swgUserInterface/hud: CuiWorkspace (GlassPane, WorkspaceIcon), CuiMenuInfoHelper, CuiRadialMenuManager and the ground HUD
# screens SwgCuiHud / SwgCuiHudGround / SwgCuiStatusGround.
if(NOT TARGET swg_client_userinterface)
    message(FATAL_ERROR "src/client/swgUserInterface/hud needs swg_client_userinterface (src/client/userInterface): add it first")
endif()
add_library(swg_client_hud STATIC
    CuiMenuInfoHelper.cpp
    CuiMenuInfoTable.cpp
    CuiRadialMenuManager.cpp
    CuiRadialMenuPopulate.cpp
    CuiWorkspace.cpp
    CuiWorkspaceIcon.cpp
    SwgCuiHud.cpp
    SwgCuiHudGround.cpp
    SwgCuiHudServices.cpp
    SwgCuiMfdStatus.cpp
    SwgCuiReticle.cpp
    SwgCuiStatusGround.cpp)
target_include_directories(swg_client_hud PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# GameObjectTypes.h (header only: GameObjectTypes::isTypeOf) is shared with src/client/game/object without linking that library
target_include_directories(swg_client_hud PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../game/object)
target_compile_features(swg_client_hud PUBLIC cxx_std_17)
target_link_libraries(swg_client_hud PUBLIC swg_client_userinterface swg_client_ui swg_client_ui_data swg_client_ui_menu swg_shared_message_dispatch
    swg_shared_network_messages swg_shared_object swg_shared_utility swg_shared_diagnostics swg_shared_foundation_core)
# SwgCuiStatusGround keeps the last ClientMfdStatusUpdateMessage (MiscServerClientMessages.h)
target_link_libraries(swg_client_hud PUBLIC swg_shared_network_messages_world)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_hud)
elseif(MSVC)
    target_compile_options(swg_client_hud PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
