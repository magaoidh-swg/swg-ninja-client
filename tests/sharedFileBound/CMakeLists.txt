# sharedFile tests.  Standalone:
#   cmake -S tests/sharedFileBound -B build/sharedFileBound -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/sharedFileBound --target sharedfile_unit_test strict_iff_test
#   ctest --test-dir build/sharedFileBound
# As part of the top-level build: add_subdirectory(src/shared/sharedFile), add_subdirectory(tests/sharedFileBound).
#
# sharedfile_unit_test : behaviour of the classes on synthetic fixtures (TRE/TOC archives built by the test,
#                        IFF round trips, config driven install, IndentedFileWriter, AsynchronousLoader).
# strict_iff_test      : the strict IFF reader on files built by the test.
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_sharedfile_bound_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_SFT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_SFT_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_file_bound)
    add_subdirectory(${SWG_SFT_ROOT}/src/shared/sharedFile ${CMAKE_BINARY_DIR}/src_shared_sharedFile)
endif()

# TestHarness.h is the one of the foundation tests.
set(SWG_SFT_HARNESS_DIR "${SWG_SFT_ROOT}/tests/foundation")

enable_testing()

# strict_iff_test : the strict IFF reader (src/shared/sharedFile/strict/StrictIff.h) on the Iff of this library -- wrong tags, truncated chunks, unconsumed data.
add_executable(strict_iff_test strict_iff_test.cpp)
target_link_libraries(strict_iff_test PRIVATE swg_shared_file_bound swg_shared_strict_iff)
target_include_directories(strict_iff_test PRIVATE ${SWG_SFT_HARNESS_DIR})
target_compile_options(strict_iff_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
add_test(NAME strict_iff_test COMMAND strict_iff_test)
set_tests_properties(strict_iff_test PROPERTIES TIMEOUT 120)

add_executable(sharedfile_unit_test sharedfile_unit_test.cpp)
target_link_libraries(sharedfile_unit_test PRIVATE swg_shared_file_bound)
target_include_directories(sharedfile_unit_test PRIVATE ${SWG_SFT_HARNESS_DIR})
target_compile_options(sharedfile_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
add_test(NAME sharedfile_unit_test COMMAND sharedfile_unit_test)
set_tests_properties(sharedfile_unit_test PROPERTIES TIMEOUT 300)
