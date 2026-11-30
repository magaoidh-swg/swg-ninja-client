# UI effectors and the permanent game workspace.  Every test name starts with "w12_03_" (ctest -R w12_03_).
#   w12_03_ui_effectors_test       the effector classes (properties, loaders, Effect() arithmetic derived by hand), UIManager's effector list (execute / cancel /
#                                  step / destroy) and the widget hooks (OnShowEffector ..., EffectorExecute / EffectorCancel)
#   w12_03_game_workspace_test     CuiWorkspace::setGameWorkspace binds the mediator host service for good; the window routes of the factory open in the workspace
# As part of the top-level build: add_subdirectory(tests/uiEffectors) (after tests/gameMenuKeys).
get_filename_component(SWG_W12_03_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_ui)
    add_executable(w12_03_ui_effectors_test w12_03_ui_effectors_test.cpp)
    target_link_libraries(w12_03_ui_effectors_test PRIVATE swg_client_ui swg_shared_file swg_shared_config)
    target_include_directories(w12_03_ui_effectors_test PRIVATE ${SWG_W12_03_ROOT}/tests/foundation)
    add_test(NAME w12_03_ui_effectors_test COMMAND w12_03_ui_effectors_test)
    set_tests_properties(w12_03_ui_effectors_test PROPERTIES TIMEOUT 600)
    if(MSVC)
        target_compile_options(w12_03_ui_effectors_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()

# the permanent game workspace (needs the HUD library: CuiWorkspace, CuiMediatorFactory)
if(TARGET swg_client_hud)
    add_executable(w12_03_game_workspace_test w12_03_game_workspace_test.cpp)
    target_link_libraries(w12_03_game_workspace_test PRIVATE swg_client_hud swg_shared_object swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w12_03_game_workspace_test PRIVATE ${SWG_W12_03_ROOT}/tests/cuiCore ${SWG_W12_03_ROOT}/tests/foundation ${SWG_W12_03_ROOT}/tests/ui)
    add_test(NAME w12_03_game_workspace_test COMMAND w12_03_game_workspace_test)
    set_tests_properties(w12_03_game_workspace_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(w12_03_game_workspace_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
