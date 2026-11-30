# Tests of the first window openings, under [ClientImprovements] smoothPlay.  Every test name starts with "w35_04_" (ctest -R ^w35_04_).
#   w35_04_ui_fast_paths_test     the UI parts against their v1.0 paths in one process: the remembered conversions (UIUtils::SetFastConversions: the same texts,
#                                 values and results as the v1.0 FormatFloat / FormatLong / FormatPoint / FormatColor / ParseFloat / ParseLong / ParsePoint /
#                                 ParseColor for special, random and malformed input), the remembered sorted property name lists (UIBaseObject::SetFastPropertyNames:
#                                 the same lists, duplicates and linked properties of pages of 8 widget classes with random properties); the times printed
cmake_minimum_required(VERSION 3.16)

function(swg_w3504_warnings target)
    if(COMMAND swg_target_warnings)
        swg_target_warnings(${target})
    elseif(MSVC)
        target_compile_options(${target} PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    target_compile_definitions(${target} PRIVATE NOMINMAX)
endfunction()

if(TARGET swg_client_ui)
    add_executable(w35_04_ui_fast_paths_test w35_04_ui_fast_paths_test.cpp)
    target_link_libraries(w35_04_ui_fast_paths_test PRIVATE swg_client_ui)
    swg_w3504_warnings(w35_04_ui_fast_paths_test)
    add_test(NAME w35_04_ui_fast_paths_test COMMAND w35_04_ui_fast_paths_test)
    set_tests_properties(w35_04_ui_fast_paths_test PROPERTIES TIMEOUT 300 RUN_SERIAL TRUE)
endif()
