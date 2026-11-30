# Combat presentation tests (combat playback actions, ground projectiles, client effect messages, animation message events, blob shadows).  Every test name starts with "w12_02_"
# (ctest -R w12_02_).  Part of the top-level build: add_subdirectory(tests/w12_02) (after tests/w11_02).
#   w12_02_projectile_test   Projectile / NonTrackingProjectile / TrackingProjectile on real Objects, ProjectileDynamics, ClientWorld and ClientEffectManager (hand-computed frames)
#   w12_02_fire_setup_test   FireSetupActionTemplate::update on a real PlaybackScript with a fake skeletal animation (shot threads), FireProjectileAction triggers, the pure helpers
#   w12_02_effect_messages_test   PlayClientEffect* / PlayClientEvent* messages (packed bytes in the GameMessageEnvelope) through the production Receiver into ClientEffectManager / ClientEventManager
get_filename_component(SWG_W12_02_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_client_game_combat_actions)
    message(STATUS "tests/w12_02: swg_client_game_combat_actions not configured -- skipped")
    return()
endif()

function(swg_w12_02_test target)
    add_executable(${target} ${ARGN})
    target_link_libraries(${target} PRIVATE swg_client_game_combat_actions swg_client_game_effect swg_client_game_playback swg_client_animation swg_shared_diagnostics)
    target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W12_02_ROOT}/tests/foundation ${SWG_W12_02_ROOT}/tests/playback ${SWG_W12_02_ROOT}/tests/effect)
    target_compile_features(${target} PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endfunction()

swg_w12_02_test(w12_02_projectile_test w12_02_projectile_test.cpp)
add_test(NAME w12_02_projectile_test COMMAND w12_02_projectile_test)
set_tests_properties(w12_02_projectile_test PROPERTIES TIMEOUT 300)

swg_w12_02_test(w12_02_fire_setup_test w12_02_fire_setup_test.cpp)
add_test(NAME w12_02_fire_setup_test COMMAND w12_02_fire_setup_test)
set_tests_properties(w12_02_fire_setup_test PROPERTIES TIMEOUT 300)

# the tests that need the production bindings of the game core (CombatEffectBindings lives in swg_client_game_core)
if(TARGET swg_client_game_core)
    add_executable(w12_02_effect_messages_test w12_02_effect_messages_test.cpp)
    target_link_libraries(w12_02_effect_messages_test PRIVATE swg_client_game_core swg_client_game_combat_actions swg_client_game_effect swg_shared_diagnostics)
    target_include_directories(w12_02_effect_messages_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W12_02_ROOT}/tests/foundation ${SWG_W12_02_ROOT}/tests/playback ${SWG_W12_02_ROOT}/tests/effect)
    target_compile_features(w12_02_effect_messages_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(w12_02_effect_messages_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w12_02_effect_messages_test COMMAND w12_02_effect_messages_test)
    set_tests_properties(w12_02_effect_messages_test PROPERTIES TIMEOUT 300)
endif()
