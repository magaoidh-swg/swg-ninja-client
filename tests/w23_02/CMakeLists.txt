# Tests of the space HUD core -- SwgCuiHudSpace, SwgCuiHudWindowManagerSpace, SwgCuiHudActionSpace, SwgCuiShipReticle, CuiArcGuage, SwgCuiSpaceMissileCount,
# SwgCuiStatusSpace, CuiShipInfo / CuiShipSelfInfo / CuiShipTargetInfo and the ship target indicator SpaceTargetBracketOverlay.
# Every test name starts with "w23_02_" (ctest -R ^w23_02_).  Part of the top-level build: add_subdirectory in tests/CMakeLists.txt.
#   w23_02_space_hud_unit_test     the screens on synthetic pages through a fake SpaceHud::Host (hand-derived expectations) and the overlay's pure functions
get_filename_component(SWG_W23_02_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

# ---- the screens on synthetic pages -------------------------------------------------------------------------------------------------------------------
if(TARGET swg_client_swgcui_space_hud AND TARGET swg_client_game_space_visuals)
    add_executable(w23_02_space_hud_unit_test w23_02_space_hud_unit_test.cpp)
    target_link_libraries(w23_02_space_hud_unit_test PRIVATE swg_client_swgcui_space_hud swg_client_game_space_visuals swg_shared_math swg_shared_utility swg_shared_file
        swg_shared_config swg_shared_diagnostics)
    target_include_directories(w23_02_space_hud_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W23_02_ROOT}/tests/foundation ${SWG_W23_02_ROOT}/tests/groundHud)
    target_link_options(w23_02_space_hud_unit_test PRIVATE /DEBUG)
    target_compile_features(w23_02_space_hud_unit_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_definitions(w23_02_space_hud_unit_test PRIVATE NOMINMAX)
        target_compile_options(w23_02_space_hud_unit_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w23_02_space_hud_unit_test COMMAND w23_02_space_hud_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w23_02_space_hud_unit_test PROPERTIES TIMEOUT 180)
endif()
