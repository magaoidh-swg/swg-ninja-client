# swg_client_audio_backend -- the Miles replacement back end, part 1: MilesReplacement (a MilesApi without Mss32.dll), the integer
# mixer of Miles 6.5e (MilesMixer), WAV and MP3 decoding (WavFormat, Mp3Decoder over the vendored minimp3), the WASAPI and memory sinks
# (AudioSink), the trace replayer (MilesTraceReplayer).
# Part 2: the 3D laws of Miles Fast 2D Positional Audio and the occlusion low-pass (MilesSpatial).
#
# It needs only the header Miles.h of src/client/audio (the MilesApi types); swg_client_audio links it for the [ClientAudio] back-end selection
# (AudioBackEnd.cpp).  Top-level integration: add_subdirectory(src/third_party/minimp3) and add_subdirectory(src/client/audio/backend) before
# add_subdirectory(src/client/audio).
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_third_party_minimp3)
    message(FATAL_ERROR "src/client/audio/backend needs swg_third_party_minimp3 (add_subdirectory(src/third_party/minimp3) first)")
endif()

add_library(swg_client_audio_backend STATIC
    WavFormat.cpp
    Mp3Decoder.cpp
    MilesMixer.cpp
    MilesSpatial.cpp
    MilesStream.cpp
    AudioSink.cpp
    MilesReplacement.cpp
    MilesTraceReplayer.cpp)
target_include_directories(swg_client_audio_backend PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(swg_client_audio_backend PRIVATE swg_third_party_minimp3 PUBLIC ole32)
target_compile_features(swg_client_audio_backend PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_audio_backend PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
