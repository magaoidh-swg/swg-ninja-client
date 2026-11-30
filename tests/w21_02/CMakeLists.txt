# Tests: UI and CUI remainders -- the NetworkStatusManager listener of CuiManager, CuiManager::playUiEffect, the CuiManagerManager steps and the
# MFD status update of SwgCuiStatusGround.
# Every test name starts with "w21_02_" (ctest -R ^w21_02_).  Part of the top-level build: add_subdirectory in tests/CMakeLists.txt.
#   w21_02_network_status_test   the NetworkStatusManager listener: ErrorMessage -> a message box "<name> : <description>", the previous box closes first, the CLOSED message
#                                clears the pointer, NewbieTutorialRequest("changeMouseMode") -> CuiIoWin mode callback -> NewbieTutorialResponse
#   w21_02_ui_effect_test        CuiManager::playUiEffect: the token rules (prefix keys, "=" behind the key, " ," and "=:+"), page / active / reset / cancel / effect, the effector's
#                                properties, the root page without "page", the warnings
#   w21_02_manager_steps_test    GroundHudBindings::install plugs the CuiManagerManager steps and their remove steps in (no UNIMPLEMENTED report)
#   w21_02_status_update_test    SwgCuiStatusGround::handleMfdStatusUpdate / onMfdStatusUpdate (same scene: arrow + distance, other scene: planet name, the held message replayed by
#                                update)
get_filename_component(SWG_W21_02_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

# ---- the NetworkStatusManager listener -----------------------------------------------------------------------------------------------------------------
if(TARGET swg_client_userinterface)
    add_executable(w21_02_network_status_test w21_02_network_status_test.cpp)
    target_link_libraries(w21_02_network_status_test PRIVATE swg_client_userinterface swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w21_02_network_status_test PRIVATE ${SWG_W21_02_ROOT}/tests/foundation)
    target_compile_features(w21_02_network_status_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(w21_02_network_status_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w21_02_network_status_test COMMAND w21_02_network_status_test)
    set_tests_properties(w21_02_network_status_test PROPERTIES TIMEOUT 120)

    add_executable(w21_02_ui_effect_test w21_02_ui_effect_test.cpp)
    target_link_libraries(w21_02_ui_effect_test PRIVATE swg_client_userinterface swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w21_02_ui_effect_test PRIVATE ${SWG_W21_02_ROOT}/tests/cuiCore ${SWG_W21_02_ROOT}/tests/foundation)
    target_compile_features(w21_02_ui_effect_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(w21_02_ui_effect_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w21_02_ui_effect_test COMMAND w21_02_ui_effect_test)
    set_tests_properties(w21_02_ui_effect_test PROPERTIES TIMEOUT 120)
endif()

# ---- the CuiManagerManager steps ---------------------------------------------------------------------------------------------------------------------
if(TARGET swg_client_ground_hud_bindings)
    add_executable(w21_02_manager_steps_test w21_02_manager_steps_test.cpp)
    target_link_libraries(w21_02_manager_steps_test PRIVATE swg_client_ground_hud_bindings swg_shared_localization swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w21_02_manager_steps_test PRIVATE ${SWG_W21_02_ROOT}/tests/foundation ${SWG_W21_02_ROOT}/tests/cuiCore)
    target_compile_features(w21_02_manager_steps_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(w21_02_manager_steps_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w21_02_manager_steps_test COMMAND w21_02_manager_steps_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w21_02_manager_steps_test PROPERTIES TIMEOUT 180)
endif()

# ---- the status panel's MFD update ---------------------------------------------------------------------------------------------------------------------
if(TARGET swg_client_hud)
    add_executable(w21_02_status_update_test w21_02_status_update_test.cpp)
    target_link_libraries(w21_02_status_update_test PRIVATE swg_client_hud swg_shared_object swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    target_include_directories(w21_02_status_update_test PRIVATE ${SWG_W21_02_ROOT}/tests/hudGroundChat ${SWG_W21_02_ROOT}/tests/foundation)
    target_compile_features(w21_02_status_update_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(w21_02_status_update_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w21_02_status_update_test COMMAND w21_02_status_update_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w21_02_status_update_test PROPERTIES TIMEOUT 120)
endif()
