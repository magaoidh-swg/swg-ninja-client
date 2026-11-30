# swg_shared_frame_stutter: which part of a long frame took its time -- the steps of the main loop and named scopes of the loaders, written as
# "[stutter]" lines for the frames over a threshold, with the counts of frames over 50 / 100 / 250 ms (FrameStutter.h).  Reconstruction diagnostics, no original
# counterpart; the same on both paths of [ClientImprovements] smoothPlay.  Needs swg_shared_debug (Log) from src/shared/CMakeLists.txt.
cmake_minimum_required(VERSION 3.16)

add_library(swg_shared_frame_stutter STATIC FrameStutter.cpp)
target_include_directories(swg_shared_frame_stutter PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_frame_stutter PUBLIC swg_shared_debug)
target_compile_features(swg_shared_frame_stutter PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_frame_stutter PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
