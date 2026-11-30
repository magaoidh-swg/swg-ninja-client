# The crash paths of the x64 port that no crash test reaches.  ctest -R ^w64d_03_
#   w64d_03_crash_paths   the linker map's address column (8 digits on x86, 16 digits and the 0x140000000 base on x64) and its rejections, the width of the
#                         access violation text for addresses with a non zero high half, and (x64) the RtlVirtualUnwind fallback walker against
#                         RtlCaptureStackBackTrace (the system's own unwinder)
if(TARGET swg_shared_crash_report)
    add_executable(w64d_03_crash_paths_test crash_paths_test.cpp)
    target_link_libraries(w64d_03_crash_paths_test PRIVATE swg_shared_crash_report swg_shared_debug)
    target_compile_features(w64d_03_crash_paths_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(w64d_03_crash_paths_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w64d_03_crash_paths COMMAND w64d_03_crash_paths_test)
    set_tests_properties(w64d_03_crash_paths PROPERTIES TIMEOUT 120)
endif()
