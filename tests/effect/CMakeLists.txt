# Client effect and combat playback tests.  Added by the top-level tests/CMakeLists.txt; needs the libraries of src/client/game/effect.
#   effect_unit_test    behaviour of ClientEffectTemplate (.cef loaders 0001 / 0002 / 0003), ClientEffectTemplateList, the effect factories,
#                       ClientEffectManager bookkeeping and ClientEventManager on synthetic files (no client install needed).
#   effect_object_test  PositionClientEffect::execute and ObjectClientEffect::execute on real Objects / Appearances in a ClientWorld, with recording fakes
#                       for the asset lists, audio and game state.
#   combat_unit_test    ClientCombatPlaybackManager and the playback script selection on synthetic files.
cmake_minimum_required(VERSION 3.16)
if(NOT TARGET swg_client_game_effect OR NOT TARGET swg_client_game_combat_playback)
    message(STATUS "tests/effect: swg_client_game_effect not configured -- skipped")
    return()
endif()

get_filename_component(SWG_FX_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

function(swg_effect_test target)
    add_executable(${target} ${ARGN})
    target_link_libraries(${target} PRIVATE swg_client_game_effect swg_client_game_combat_playback swg_client_game_playback swg_client_animation)
    target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_FX_ROOT}/tests/foundation ${SWG_FX_ROOT}/tests/playback)
    target_compile_features(${target} PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endfunction()

swg_effect_test(effect_unit_test effect_unit_test.cpp)
add_test(NAME effect_unit_test COMMAND effect_unit_test)
set_tests_properties(effect_unit_test PROPERTIES TIMEOUT 300)

swg_effect_test(effect_object_test effect_object_test.cpp)
add_test(NAME effect_object_test COMMAND effect_object_test)
set_tests_properties(effect_object_test PROPERTIES TIMEOUT 300)
target_link_options(effect_object_test PRIVATE /MAP)

swg_effect_test(combat_unit_test combat_unit_test.cpp)
target_link_libraries(combat_unit_test PRIVATE swg_client_game_object_template)
add_test(NAME combat_unit_test COMMAND combat_unit_test)
set_tests_properties(combat_unit_test PROPERTIES TIMEOUT 300)
