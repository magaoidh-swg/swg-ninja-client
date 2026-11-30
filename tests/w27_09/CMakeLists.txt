# tests: robustness of the diagnostics.  Every test name starts with "w27_09_" (ctest -R ^w27_09_).
#   w27_09_robustness_test           DbgHelpLock (profiler and CrashCapture share one dbghelp lock), the atomic MessageDispatch live counters under four threads, and a crash
#                                    inside a profiled region (child process, six runs): a normal crash report, minidump and exit code
if(TARGET swg_shared_crash_report AND TARGET swg_shared_runtime_probe AND TARGET swg_shared_message_dispatch)
    add_executable(w27_09_robustness_test w27_09_robustness_test.cpp)
    target_link_libraries(w27_09_robustness_test PRIVATE swg_shared_crash_report swg_shared_runtime_probe swg_shared_message_dispatch swg_shared_debug)
    target_compile_features(w27_09_robustness_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(w27_09_robustness_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w27_09_robustness_test COMMAND w27_09_robustness_test)
    set_tests_properties(w27_09_robustness_test PROPERTIES TIMEOUT 900)
endif()
