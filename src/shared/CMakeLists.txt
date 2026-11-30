# Shared engine-style libraries (foundation / file / config). Standalone-friendly; no external dependencies.
add_library(swg_shared_foundation STATIC foundation/Crc.cpp foundation/Md5.cpp)
target_include_directories(swg_shared_foundation PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/foundation)
target_compile_features(swg_shared_foundation PUBLIC cxx_std_17)

add_library(swg_shared_file STATIC file/Inflate.cpp file/Iff.cpp file/TreeFile.cpp)
target_include_directories(swg_shared_file PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/file)
target_link_libraries(swg_shared_file PUBLIC swg_shared_foundation swg_shared_asynchronous_loader)   # TreeFile::normalizePath = TreeFileName::fixUp
target_link_libraries(swg_shared_file PUBLIC swg_shared_frame_stutter)   # improved, diagnostics: the "file" scope of TreeFile::open in the "[stutter]" lines

add_library(swg_shared_config STATIC config/ConfigFile.cpp)
target_include_directories(swg_shared_config PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/config)
target_compile_features(swg_shared_config PUBLIC cxx_std_17)

add_library(swg_shared_debug STATIC debug/Log.cpp)
target_include_directories(swg_shared_debug PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/debug)
target_compile_features(swg_shared_debug PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_debug PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
endif()

add_subdirectory(terrain)
