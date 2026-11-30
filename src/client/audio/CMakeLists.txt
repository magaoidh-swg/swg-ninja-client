# swg_client_audio -- clientAudio over Miles 6.5 (SetupClientAudio, ConfigClientAudio, Audio, SoundTemplate family, Sound2/2d/3d).
#
# Standalone:  add_subdirectory(src/client/audio)  after src/shared, src/shared/foundation, src/shared/random, src/shared/math,
#              src/shared/utility.
# Top-level integration (exact lines, in this order, after add_subdirectory(src/shared/utility) and src/client/appearance):
#     add_subdirectory(src/client/audio)
#     add_subdirectory(tests/audio)
#
# Runtime: MSS32.DLL (third party) is bound at run time by Miles::loadLibrary, there is no link dependency on it.
# AudioBackEnd ([ClientAudio] audioBackEnd) chooses Mss32.dll or the Miles replacement of src/client/audio/backend, which must be added
# first (add_subdirectory(src/third_party/minimp3) and add_subdirectory(src/client/audio/backend) before this directory).
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_foundation swg_shared_foundation_core swg_shared_file swg_shared_config swg_shared_math swg_shared_random swg_shared_utility)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/audio needs ${dep}: add the src/shared libraries first")
    endif()
endforeach()

# the back end (the top level adds it first; a standalone use of this directory brings it along)
if(NOT TARGET swg_third_party_minimp3)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/minimp3 ${CMAKE_BINARY_DIR}/src_third_party_minimp3)
endif()
if(NOT TARGET swg_client_audio_backend)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/backend ${CMAKE_BINARY_DIR}/src_client_audio_backend)
endif()

add_library(swg_client_audio STATIC
    Miles.cpp
    MilesTrace.cpp          # SWG_MILES_TRACE call trace (x64 port tooling, off by default)
    MilesCapture.cpp        # SWG_MILES_CAPTURE output capture through a virtual waveOut device (x86 only)
    AudioBackEnd.cpp        # [ClientAudio] audioBackEnd -- Mss32.dll or the Miles replacement (src/client/audio/backend)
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
    swg_shared_foundation_core swg_shared_file swg_shared_config swg_shared_math swg_shared_random swg_shared_utility swg_client_audio_backend)
target_compile_features(swg_client_audio PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_audio PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
