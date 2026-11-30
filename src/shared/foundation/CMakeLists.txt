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
    Os.cpp
    OsWindow.cpp
    ApplicationVersion.cpp
    SetupSharedFoundation.cpp
    ../debug/PerformanceTimer.cpp)
target_include_directories(swg_shared_foundation_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../debug)
target_link_libraries(swg_shared_foundation_core PUBLIC swg_shared_foundation swg_shared_config swg_shared_debug advapi32 shell32 user32)
target_compile_features(swg_shared_foundation_core PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_foundation_core PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
