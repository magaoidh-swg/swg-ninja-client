# sharedThread: Thread / MainThread / FuncPtrThreadZero, ThreadHandle, runThread, SetupSharedThread.
# Needs swg_shared_foundation_core (PerThreadData, ExitChain, Os::setThreadName): add_subdirectory(src/shared/foundation) first.
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_shared_foundation_core)
    message(FATAL_ERROR "src/shared/thread needs swg_shared_foundation_core: add_subdirectory(src/shared/foundation) first")
endif()

add_library(swg_shared_thread STATIC
    Thread.cpp
    RunThread.cpp
    SetupSharedThread.cpp)
target_include_directories(swg_shared_thread PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_thread PUBLIC swg_shared_foundation_core)
target_compile_features(swg_shared_thread PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_thread PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
