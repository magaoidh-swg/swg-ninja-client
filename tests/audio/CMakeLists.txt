# clientAudio tests.
# Standalone:  cmake -S tests/audio -B build/audio -G Ninja -DCMAKE_BUILD_TYPE=Release
#   then  cmake --build build/audio && ctest --test-dir build/audio --output-on-failure
#
#   audio_unit_test       Audio over a recording Miles shim: the sample information of a file (the AILSOUNDINFO mapping, the empty
#                         result for a missing file or with Miles off) and the two unreferenced Sound2 globals.
# MilesShim.cpp / MilesShim.h and AudioTestEnv.h are shared with the other audio test directories.
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_audio_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
    function(swg_target_warnings target)
        target_compile_options(${target} PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endfunction()
endif()

get_filename_component(SWG_AU_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_AU_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_AU_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)
    add_subdirectory(${SWG_AU_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_math)
    add_subdirectory(${SWG_AU_ROOT}/src/shared/math ${CMAKE_BINARY_DIR}/src_shared_math)
endif()
if(NOT TARGET swg_shared_utility)
    add_subdirectory(${SWG_AU_ROOT}/src/shared/utility ${CMAKE_BINARY_DIR}/src_shared_utility)
endif()
if(NOT TARGET swg_client_audio)
    add_subdirectory(${SWG_AU_ROOT}/src/client/audio ${CMAKE_BINARY_DIR}/src_client_audio)
endif()

enable_testing()

add_executable(audio_unit_test audio_unit_test.cpp MilesShim.cpp)
target_link_libraries(audio_unit_test PRIVATE swg_client_audio)
target_include_directories(audio_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(audio_unit_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(audio_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME audio_unit_test COMMAND audio_unit_test)
set_tests_properties(audio_unit_test PROPERTIES TIMEOUT 900)
