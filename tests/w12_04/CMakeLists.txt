# World overlay tests.  Every test name starts with "w12_04_" (ctest -R w12_04_).  Part of the top-level build:
# add_subdirectory(tests/w12_04) (after tests/w12_02).
#   w12_04_text_overlay_test     CuiTextManager (queue, fonts, render order / size / opacity / GOD MODE / status string), the colour types of CuiGameColorManager::findTypeForObject, the
#                                fly text object (TimerObject + FadingTextAppearance + rising dynamics) and the controller message 0x1bd (no install)
#   w12_04_overlay_seams_test  the target bracket seams of SwgCuiAllTargets over fake templates (no install): bound, the posture tables of the hit chance estimate, the camera
#                                seams over a camera with a known frustum, the candidate record, the object sphere, no UNIMPLEMENTED report
get_filename_component(SWG_W12_04_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_client_screen_hosts)
    message(STATUS "tests/w12_04: swg_client_screen_hosts not configured -- skipped")
    return()
endif()

set(SWG_W12_04_LIBS swg_client_screen_hosts swg_client_ground_hud_bindings swg_client_cui_combat_install swg_client_game_object swg_client_game_object_template
    swg_client_skeletal_appearance swg_shared_localization swg_shared_utility swg_shared_file swg_shared_config swg_shared_diagnostics)

add_executable(w12_04_overlay_seams_test w12_04_overlay_seams_test.cpp)
target_link_libraries(w12_04_overlay_seams_test PRIVATE ${SWG_W12_04_LIBS})
target_include_directories(w12_04_overlay_seams_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W12_04_ROOT}/tests/foundation ${SWG_W12_04_ROOT}/tests/common ${SWG_W12_04_ROOT}/tests/clientGraphics)
target_compile_definitions(w12_04_overlay_seams_test PRIVATE NOMINMAX)
target_compile_features(w12_04_overlay_seams_test PRIVATE cxx_std_17)
add_test(NAME w12_04_overlay_seams_test COMMAND w12_04_overlay_seams_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w12_04_overlay_seams_test PROPERTIES TIMEOUT 180)

add_executable(w12_04_text_overlay_test w12_04_text_overlay_test.cpp)
target_link_libraries(w12_04_text_overlay_test PRIVATE ${SWG_W12_04_LIBS})
target_include_directories(w12_04_text_overlay_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W12_04_ROOT}/tests/foundation ${SWG_W12_04_ROOT}/tests/common ${SWG_W12_04_ROOT}/tests/clientGraphics
    ${SWG_W12_04_ROOT}/tests/ui)
target_compile_definitions(w12_04_text_overlay_test PRIVATE NOMINMAX)
target_compile_features(w12_04_text_overlay_test PRIVATE cxx_std_17)
add_test(NAME w12_04_text_overlay_test COMMAND w12_04_text_overlay_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w12_04_text_overlay_test PROPERTIES TIMEOUT 180)

if(MSVC)
    target_compile_options(w12_04_text_overlay_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    target_compile_options(w12_04_overlay_seams_test PRIVATE /W4 /wd4458 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
