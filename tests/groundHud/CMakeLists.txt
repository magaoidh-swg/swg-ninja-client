# Ground HUD tests.  Every test name starts with "w10i_" (ctest -R ^w10i_).
#   w10i_02_actionmanager_test   CuiActionManager: scene types, add / perform / remove, owned actions (hand-derived expectations)
#   w10i_02_hud_unit_test        SwgCuiHudWindowManager::update(float) / toggleInventory / update, GroundHudBindings (manager steps, core hooks, action registry,
#                                the documented unbound hooks), SwgCuiHudGround over the bound hooks (window manager + action handler, the router)
#   w10i_final_bindings_test     the bindings between the HUD packages and the older screen libraries over a NetworkScene with a player creature
# As part of the top-level build: add_subdirectory(tests/groundHud) (after tests/hud).
get_filename_component(SWG_W10I02_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_cui_settings)
    add_executable(w10i_02_actionmanager_test w10i_02_actionmanager_test.cpp)
    target_link_libraries(w10i_02_actionmanager_test PRIVATE swg_client_cui_settings swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w10i_02_actionmanager_test PRIVATE ${SWG_W10I02_ROOT}/tests/foundation)
    add_test(NAME w10i_02_actionmanager_test COMMAND w10i_02_actionmanager_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w10i_02_actionmanager_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(w10i_02_actionmanager_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()

if(TARGET swg_client_ground_hud_bindings)
    add_executable(w10i_02_hud_unit_test w10i_02_hud_unit_test.cpp)
    target_link_libraries(w10i_02_hud_unit_test PRIVATE swg_client_ground_hud_bindings swg_shared_localization swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w10i_02_hud_unit_test PRIVATE ${SWG_W10I02_ROOT}/tests/foundation ${SWG_W10I02_ROOT}/tests/cuiCore)
    add_test(NAME w10i_02_hud_unit_test COMMAND w10i_02_hud_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w10i_02_hud_unit_test PROPERTIES TIMEOUT 180)
    if(MSVC)
        target_compile_options(w10i_02_hud_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()

# the bindings between the HUD packages and the older screen libraries (the profanity flag of Game, ConfigClientGame's shared keys, the
# CombatHud::Services queries, the default command parser's hooks) over a NetworkScene with a player creature; hand-derived expectations, no client install
if(TARGET swg_client_ground_hud_bindings AND TARGET swg_client_cui_commerce_binding)
    add_executable(w10i_final_bindings_test w10i_final_bindings_test.cpp)
    target_link_libraries(w10i_final_bindings_test PRIVATE swg_client_ground_hud_bindings swg_client_cui_commerce_binding swg_client_game_object swg_client_game_object_template
        swg_shared_localization swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w10i_final_bindings_test PRIVATE ${SWG_W10I02_ROOT}/tests/foundation ${SWG_W10I02_ROOT}/tests/common ${SWG_W10I02_ROOT}/tests/clientGraphics)
    target_compile_definitions(w10i_final_bindings_test PRIVATE NOMINMAX)
    add_test(NAME w10i_final_bindings_test COMMAND w10i_final_bindings_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w10i_final_bindings_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(w10i_final_bindings_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
