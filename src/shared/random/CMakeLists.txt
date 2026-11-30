# sharedRandom reconstruction (Random, RandomGenerator, SetupSharedRandom/ConfigSharedRandom).  ExitChain comes from
# sharedFoundation (swg_shared_foundation_core, src/shared/foundation).
# Integrate from the top level with:   add_subdirectory(src/shared/random)   (after add_subdirectory(src/shared))
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_shared_config OR NOT TARGET swg_shared_foundation_core)
    message(FATAL_ERROR "src/shared/random needs swg_shared_config and swg_shared_foundation_core: add_subdirectory(src/shared) and add_subdirectory(src/shared/foundation) first")
endif()

if(NOT TARGET swg_shared_random)
    add_library(swg_shared_random STATIC
        RandomGenerator.cpp
        Random.cpp
        SetupSharedRandom.cpp)
    target_include_directories(swg_shared_random PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_shared_random PUBLIC swg_shared_foundation_core swg_shared_config)
    target_compile_features(swg_shared_random PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_shared_random PRIVATE /W4)
    endif()
endif()
