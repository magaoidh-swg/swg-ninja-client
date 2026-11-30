# swg_shared_runtime_probe: the run time probe of the reconstructed client -- frame time, process memory / address space / handles / threads and
# registered object counts sampled at a fixed interval and written to the log as "[perf]" lines (RuntimeProbe.h).  Reconstruction diagnostics: no original
# counterpart.
cmake_minimum_required(VERSION 3.16)

# RuntimeHeapState.cpp, the "[perf] process heap:" line (the Windows debug heap of a process a debugger started)
# RuntimeMemoryCensus.cpp, the breakdown of the private bytes (the heaps of the process, the rest)
add_library(swg_shared_runtime_probe STATIC RuntimeProbe.cpp RuntimeProfiler.cpp RuntimeHeapState.cpp RuntimeMemoryCensus.cpp RuntimeAllocationTrace.cpp)
target_include_directories(swg_shared_runtime_probe PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_runtime_probe PUBLIC swg_shared_debug dbghelp winmm)
target_compile_features(swg_shared_runtime_probe PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_runtime_probe PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
