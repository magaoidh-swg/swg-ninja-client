# swg_client_audio -- clientAudio over Miles 6.5 (SetupClientAudio, ConfigClientAudio, Audio, SoundTemplate family, Sound2/2d/3d).
#
# Standalone:  add_subdirectory(src/client/audio)  after src/shared, src/shared/foundation, src/shared/random, src/shared/math,
#              src/shared/utility.
# Top-level integration (exact lines, in this order, after add_subdirectory(src/shared/utility) and src/client/appearance):
#     add_subdirectory(src/client/audio)
#     add_subdirectory(tests/audio)
#
# Runtime: MSS32.DLL (third party) is bound at run time by Miles::loadLibrary, there is no link dependency on it.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_foundation swg_shared_foundation_core swg_shared_file swg_shared_config swg_shared_math swg_shared_random swg_shared_utility)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/audio needs ${dep}: add the src/shared libraries first")
    endif()
endforeach()

add_library(swg_client_audio STATIC
    Miles.cpp
    AudioServices.cpp
    SoundId.cpp
    SoundTemplate.cpp
    Sound2dTemplate.cpp
    Sound3dTemplate.cpp
    SoundTemplateList.cpp
    Sound2.cpp
    Sound2d.cpp
    Sound3d.cpp
    Audio.cpp
    ConfigClientAudio.cpp
    SetupClientAudio.cpp)
target_include_directories(swg_client_audio PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_audio PUBLIC
    swg_shared_foundation_core swg_shared_file swg_shared_config swg_shared_math swg_shared_random swg_shared_utility)
target_compile_features(swg_client_audio PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_audio PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
