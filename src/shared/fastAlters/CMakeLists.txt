# swg_shared_fast_alters: the switch of [ClientImprovements] fastAlters that the alter paths of sharedObject, sharedContainer and
# clientGame test (FastAlters.h), the verification counters (SWG_W34_01_VERIFY) and the measurement lines (SWG_W34_01_STATS / SWG_W34_01_ALTERNATE).
# ORIGINAL DESIGN: an improvement of the reconstructed client, no original counterpart.
cmake_minimum_required(VERSION 3.16)

add_library(swg_shared_fast_alters STATIC FastAlters.cpp)
target_include_directories(swg_shared_fast_alters PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_fast_alters PUBLIC swg_shared_debug)
target_compile_features(swg_shared_fast_alters PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_fast_alters PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
