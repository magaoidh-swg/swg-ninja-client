# residual shared code: class pools (MemoryBlockManager install/remove/new/delete per class), static std::string initialisers
# the ConfigFile reconstructed from the binary.  Needs swg_shared_foundation_core (MemoryBlockManager, ExitChain):
# add_subdirectory(src/shared/foundation) first.
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_shared_foundation_core)
    message(FATAL_ERROR "src/shared/residual needs swg_shared_foundation_core: add_subdirectory(src/shared/foundation) first")
endif()

add_library(swg_shared_residual STATIC
    ClassPool.cpp
    StaticStrings.cpp
    BoundConfigFile.cpp)
target_include_directories(swg_shared_residual PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_residual PUBLIC swg_shared_foundation_core)
target_compile_features(swg_shared_residual PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_residual PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
