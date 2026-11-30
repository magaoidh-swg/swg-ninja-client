# Combat feedback tests: CuiCombatManager (target finder, intended target, peace / duel, isCombatCommand, consider
# colour, combat spam), the fly text renderer (FadingTextAppearance::render) and SwgCuiReticle.  Every test name starts with "cuicombat" (ctest regex 'cuicombat').
#   cuicombat_unit_test      behaviour with hand-derived expectations
#   cuicombat_bindings_test  the production bindings (swg_client_cui_combat_install) on the real game classes
# As part of the top-level build: add_subdirectory(src/client/cuiGame/combat) and add_subdirectory(tests/cuiCombat).
get_filename_component(SWG_CUICOMBAT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_client_cui_combat AND TARGET swg_client_combat_hud)
    set(SWG_CUICOMBAT_TEST_LIBS swg_client_cui_combat swg_client_combat_hud swg_client_hud swg_shared_object swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    set(SWG_CUICOMBAT_TEST_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_CUICOMBAT_ROOT}/tests/foundation ${SWG_CUICOMBAT_ROOT}/tests/combatHud ${SWG_CUICOMBAT_ROOT}/tests/cuiOverlays)

    add_executable(cuicombat_unit_test cuicombat_unit_test.cpp)
    target_link_libraries(cuicombat_unit_test PRIVATE ${SWG_CUICOMBAT_TEST_LIBS})
    target_include_directories(cuicombat_unit_test PRIVATE ${SWG_CUICOMBAT_TEST_INCLUDES})
    add_test(NAME cuicombat_unit_test COMMAND cuicombat_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(cuicombat_unit_test PROPERTIES TIMEOUT 120)
    if(MSVC)
        target_compile_options(cuicombat_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()

    # cuicombat_bindings_test: the production bindings (swg_client_cui_combat_install) on the real game classes
    if(TARGET swg_client_cui_combat_install)
        add_executable(cuicombat_bindings_test cuicombat_bindings_test.cpp)
        target_link_libraries(cuicombat_bindings_test PRIVATE swg_client_cui_combat_install ${SWG_CUICOMBAT_TEST_LIBS})
        target_include_directories(cuicombat_bindings_test PRIVATE ${SWG_CUICOMBAT_TEST_INCLUDES})
        add_test(NAME cuicombat_bindings_test COMMAND cuicombat_bindings_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
        set_tests_properties(cuicombat_bindings_test PROPERTIES TIMEOUT 120)
        if(MSVC)
            target_compile_options(cuicombat_bindings_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
        endif()
    endif()
endif()

# The combat commands of CuiCombatManager: install / remove, the twelve target cycling CuiActions and their dispatcher, the
# target acquisition / look-at history / callbacks, the combat commands through the command queue, the posture and collision flags.  Every test name starts with "w12_01_"
# (ctest regex ^w12_01_).
#   w12_01_combat_unit_test    behaviour with hand-derived expectations over a scripted object set
#   w12_01_hosts_test          ManagerStepBindings, the default attack through a synthetic radial_menu.iff and the command queue, acquisition feeding the default action
if(TARGET swg_client_cui_combat_install AND TARGET swg_client_game_object_template)
    set(SWG_W1201_LIBS swg_client_cui_combat_install swg_shared_collision_world swg_client_game_object swg_client_game_object_template swg_client_game_command swg_client_game_core
        swg_shared_localization swg_shared_utility swg_shared_utility_services swg_shared_file swg_shared_config swg_shared_diagnostics)
    add_executable(w12_01_combat_unit_test w12_01_combat_unit_test.cpp)
    target_link_libraries(w12_01_combat_unit_test PRIVATE ${SWG_W1201_LIBS})
    target_include_directories(w12_01_combat_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_CUICOMBAT_ROOT}/tests/foundation ${SWG_CUICOMBAT_ROOT}/tests/common ${SWG_CUICOMBAT_ROOT}/tests/clientGraphics)
    target_compile_definitions(w12_01_combat_unit_test PRIVATE NOMINMAX)
    add_test(NAME w12_01_combat_unit_test COMMAND w12_01_combat_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w12_01_combat_unit_test PROPERTIES TIMEOUT 180)
    if(MSVC)
        target_compile_options(w12_01_combat_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()

# the combat manager in the live user interface chain (step bindings, the default attack through radial_menu.iff and the command queue): it links the
# screen hosts library
if(TARGET swg_client_screen_hosts)
    set(SWG_W1201_HOST_LIBS swg_client_screen_hosts swg_client_cui_combat_install swg_client_swgcui_resource swg_client_game_object swg_client_game_object_template swg_client_ui_menu
        swg_client_ui_data swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)
    add_executable(w12_01_hosts_test w12_01_hosts_test.cpp)
    target_link_libraries(w12_01_hosts_test PRIVATE ${SWG_W1201_HOST_LIBS})
    target_include_directories(w12_01_hosts_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_CUICOMBAT_ROOT}/tests/foundation ${SWG_CUICOMBAT_ROOT}/tests/common
        ${SWG_CUICOMBAT_ROOT}/tests/clientGraphics ${SWG_CUICOMBAT_ROOT}/tests/swgCuiResource)
    target_compile_definitions(w12_01_hosts_test PRIVATE NOMINMAX)
    add_test(NAME w12_01_hosts_test COMMAND w12_01_hosts_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w12_01_hosts_test PROPERTIES TIMEOUT 180)
    if(MSVC)
        target_compile_options(w12_01_hosts_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
