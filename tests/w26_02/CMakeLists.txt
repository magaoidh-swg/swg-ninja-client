# Tests of the UI clock's pacing.  Every test name starts with "w26_02_" (ctest -R ^w26_02_).
# Part of the top-level build: add_subdirectory in tests/CMakeLists.txt.
#   w26_02_ui_pacing_unit_test     the real UIManager / UIClock with a fake millisecond clock: one notification per frame at 30 frames a second, about 62.5 a second
#                                  above 60; the one second fade (altered once per notification with the frame time) takes 1 s at 30 and fps / 62.5 s above;
#                                  an opacity effector of speed 1 takes 2 s at 30; UISystemDependancies' timer period is held
get_filename_component(SWG_W2602_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

# ---- the UI clock pacing (unit) -----------------------------------------------------------------------------------------------------------------------------------
if(TARGET swg_client_ui)
    add_executable(w26_02_ui_pacing_unit_test w26_02_ui_pacing_unit_test.cpp)
    target_link_libraries(w26_02_ui_pacing_unit_test PRIVATE swg_client_ui)
    target_include_directories(w26_02_ui_pacing_unit_test PRIVATE ${SWG_W2602_ROOT}/tests/localization/lowimage)
    add_test(NAME w26_02_ui_pacing_unit_test COMMAND w26_02_ui_pacing_unit_test)
    set_tests_properties(w26_02_ui_pacing_unit_test PROPERTIES TIMEOUT 120)
    if(COMMAND swg_target_warnings)
        swg_target_warnings(w26_02_ui_pacing_unit_test)
    elseif(MSVC)
        target_compile_options(w26_02_ui_pacing_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
