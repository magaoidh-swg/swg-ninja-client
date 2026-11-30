# swg_client_cui_widgets3d: the CUI widgets that draw game objects inside UI pages -- CuiWidget3dObjectViewer,
# CuiWidget3dObjectListViewer, CuiWidget3dPaperdoll, CuiGenericRenderer -- and their data side CuiObjectDataSource and CuiInventoryState; the UIStandardLoader
# registrations (CuiLayer::Loader) are UILoaderSetup extensions (CuiWidgets3dSetup.h; bindings/ registers the classes bound to the screens' seams).
foreach(dep swg_client_userinterface swg_client_ui swg_client_graphics_core swg_client_shader swg_client_render_world swg_client_object_special
            swg_client_skeletal_appearance swg_client_game_object swg_client_game_manufacture swg_client_cui_icons swg_client_game_combat_visuals swg_client_object swg_shared_object swg_shared_collision swg_shared_file
            swg_shared_foundation swg_shared_diagnostics swg_shared_unicode swg_shared_object_template swg_shared_math)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/cuiWidgets3d needs ${dep}: add src/client first")
    endif()
endforeach()

add_library(swg_client_cui_widgets3d STATIC
    CuiWidget3dCommon.cpp
    CuiGenericRenderer.cpp
    CuiInventoryState.cpp
    CuiTurntableAdapter.cpp
    CuiObjectDataSource.cpp
    CuiWidget3dLabel.cpp
    CuiWidget3dObjectListViewer.cpp
    CuiWidget3dObjectListViewerCamera.cpp
    CuiWidget3dObjectListViewerProperties.cpp
    CuiWidget3dObjectViewer.cpp
    CuiWidget3dPaperdoll.cpp
    CuiWidgets3dSetup.cpp
    ObjectWatcherList.cpp)
target_include_directories(swg_client_cui_widgets3d PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# CameraMath.h (header only: the x87 helpers the cameras use) is shared with src/client/game/camera without linking that library
target_include_directories(swg_client_cui_widgets3d PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../game/camera)
target_compile_features(swg_client_cui_widgets3d PUBLIC cxx_std_17)
target_link_libraries(swg_client_cui_widgets3d PUBLIC
    swg_client_userinterface swg_client_ui swg_client_graphics_core swg_client_shader swg_client_render_world swg_client_object_special
    swg_client_skeletal_appearance swg_client_game_object swg_client_game_manufacture swg_client_cui_icons swg_client_game_combat_visuals swg_client_object swg_shared_object swg_shared_collision swg_shared_file
    swg_shared_foundation swg_shared_diagnostics swg_shared_unicode swg_shared_object_template swg_shared_math)
if(COMMAND swg_target_warnings)
    swg_target_warnings(swg_client_cui_widgets3d)
elseif(MSVC)
    # /wd4458: the callback-owner parameter name of src/shared/autoDelta/AutoDelta{Map,Set,Vector}.h (not owned by this package) hides a member
    target_compile_options(swg_client_cui_widgets3d PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
