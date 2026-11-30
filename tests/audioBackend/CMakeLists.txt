# Tests of the Miles replacement back end (src/client/audio/backend).  Part of the top-level build: add_subdirectory(audioBackend) in
# tests/CMakeLists.txt.
#   w64c_05_unit_test        2D samples and streams: the mixer arithmetic on Miles' values, loop rounding, WAV answers, the trace parser, the
#                            back-end selection, handle lives
#   w64d_02_unit_test        3D samples: the Fast 2D law on Miles' values, the occlusion low-pass, a 3D handle's life, the bounded WAV stream
#                            window, a RIFF length beyond the buffer
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_client_audio)
    message(FATAL_ERROR "tests/audioBackend needs swg_client_audio (add_subdirectory(src/client/audio) first)")
endif()

get_filename_component(SWG_W64C05_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

add_library(swg_w64c05_harness STATIC AbHarness.cpp AbScenarios.cpp Ab3dScenarios.cpp)
target_link_libraries(swg_w64c05_harness PUBLIC swg_client_audio)
target_include_directories(swg_w64c05_harness PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(swg_w64c05_harness PUBLIC NOMINMAX)
target_compile_features(swg_w64c05_harness PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_w64c05_harness PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

function(swg_w64c05_exe name)
    add_executable(${name} ${ARGN} ${SWG_W64C05_ROOT}/tests/audio/MilesShim.cpp)
    target_link_libraries(${name} PRIVATE swg_w64c05_harness swg_client_audio)
    target_include_directories(${name} PRIVATE ${SWG_W64C05_ROOT}/tests/audio)
    target_compile_definitions(${name} PRIVATE NOMINMAX)
    target_compile_features(${name} PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endfunction()

enable_testing()
swg_w64c05_exe(w64c_05_unit_test w64c_05_unit_test.cpp)
add_test(NAME w64c_05_unit_test COMMAND w64c_05_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w64c_05_unit_test PROPERTIES TIMEOUT 600)
swg_w64c05_exe(w64d_02_unit_test w64d_02_unit_test.cpp)
add_test(NAME w64d_02_unit_test COMMAND w64d_02_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(w64d_02_unit_test PROPERTIES TIMEOUT 900)
