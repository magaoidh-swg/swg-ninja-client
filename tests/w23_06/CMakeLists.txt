# Tests of space combat: the space branches of GroundScene's receiver (SpaceSceneReceiver), Missile, Countermeasure,
# ShipProjectile, SpaceDeath and the FireTurret playback binding.  One regex selects them: ctest -R "^w23_06_".
#   w23_06_unit_test    asset free behaviour tests (expectations derived by hand)
# As part of the top-level build: add_subdirectory(src/client/game/spaceManagers/spaceCombat), add_subdirectory(src/client/game/combatPlayback/turret),
# add_subdirectory(tests/w23_06) (from tests/CMakeLists.txt).
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_client_game_space_combat swg_client_game_fire_turret)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "tests/w23_06 needs ${dep} (add_subdirectory(src/client/game/spaceManagers/spaceCombat) and src/client/game/combatPlayback/turret first)")
    endif()
endforeach()

get_filename_component(SWG_W2306_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

enable_testing()

# ---- unit -------------------------------------------------------------------------------------------------------------------------------------------------
add_executable(w23_06_unit_test w23_06_unit_test.cpp)
target_link_libraries(w23_06_unit_test PRIVATE swg_client_game_space_combat swg_client_game_fire_turret)
target_include_directories(w23_06_unit_test PRIVATE ${SWG_W2306_ROOT}/tests/foundation)
target_compile_features(w23_06_unit_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(w23_06_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX /utf-8)
endif()
add_test(NAME w23_06_unit_test COMMAND w23_06_unit_test)
set_tests_properties(w23_06_unit_test PROPERTIES TIMEOUT 120)
