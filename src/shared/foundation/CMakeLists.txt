# sharedFoundation runtime services (CrcString family, MemoryBlockManager, ExitChain/Fatal, Clock, PerformanceTimer,
# Os non-window subset, Watcher, MessageQueue, NetworkId, PerThreadData, ConfigSharedFoundation, SetupSharedFoundation).
# Integrate from the top level with:   add_subdirectory(src/shared/foundation)   (after add_subdirectory(src/shared))
# Requires swg_shared_foundation (Crc), swg_shared_config (ConfigFile) and swg_shared_debug (Log) from src/shared/CMakeLists.txt.
# NOTE: the recon Direct3d9 plugin (src/client/graphics/ClientGraphics/DllExportAbi.cpp) defines its own global classes
# MemoryBlockManager/PerformanceTimer/CrcString/PersistentCrcString/TemporaryCrcString/ExitChain/ConfigSharedFoundation; do not link
# this library into that DLL until DllExportAbi.cpp is switched over to these headers.
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_shared_foundation OR NOT TARGET swg_shared_config OR NOT TARGET swg_shared_debug)
    message(FATAL_ERROR "src/shared/foundation needs swg_shared_foundation, swg_shared_config and swg_shared_debug: add_subdirectory(src/shared) first")
endif()

add_library(swg_shared_foundation_core STATIC
    Fatal.cpp
    PerThreadData.cpp
    ExitChain.cpp
    MemoryBlockManager.cpp
    CrcString.cpp
    Watcher.cpp
    MessageQueue.cpp
    NetworkId.cpp
    ConfigSharedFoundation.cpp
    FloatingPointUnit.cpp
    Clock.cpp
    HighFrameRate.cpp     # [ClientImprovements] frameRateLimit / framePacing, the original's 30 frames a second pacing
    DpiAwareness.cpp      # [ClientImprovements] dpiAware, per monitor DPI awareness (Win32 + CRT only: the plugin links it too)
    X87ControlWordShadow.cpp     # [ClientImprovements] fastFpuControl, the exact shadow of the main thread's x87 control word
    FrameStartImprovements.cpp   # [ClientImprovements] fastMessagePump / fastFpuControl, their statistics and verify mode
    Os.cpp
    OsWindow.cpp
    ApplicationVersion.cpp
    SetupSharedFoundation.cpp
    ../debug/PerformanceTimer.cpp)
target_include_directories(swg_shared_foundation_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../debug)
target_link_libraries(swg_shared_foundation_core PUBLIC swg_shared_foundation swg_shared_config swg_shared_debug advapi32 shell32 user32)
# HighFrameRate reads [ClientImprovements] through the shared reader (src/shared/clientImprovements, added before this directory)
target_link_libraries(swg_shared_foundation_core PRIVATE swg_shared_client_improvements)
target_compile_features(swg_shared_foundation_core PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_foundation_core PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
# the x87 routines of X87Instructions.h / X87Precision.h on x64 (ml64, cmake/SwgX87Asm.cmake; nothing on x86)
swg_target_x87_asm(swg_shared_foundation_core X87Instructions_x64.asm
                   X87ClientSequences_x64.asm)   # the client sequences of X87ClientSequences.h
