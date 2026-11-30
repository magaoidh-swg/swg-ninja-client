# sharedImage tests.  Standalone:
#   cmake -S tests/image -B build/image -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/image && ctest --test-dir build/image
# As part of the top-level build: add_subdirectory(src/shared/image), add_subdirectory(tests/image).
#
# image_unit_test : Image / TargaFormat / ImageFormatList / ImageManipulation / SetupSharedImage behaviour.
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_image_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_IMGT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_IMGT_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_IMGT_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)   # src/shared (terrain) links it
    add_subdirectory(${SWG_IMGT_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_image)
    add_subdirectory(${SWG_IMGT_ROOT}/src/shared/image ${CMAKE_BINARY_DIR}/src_shared_image)
endif()

enable_testing()

add_executable(image_unit_test image_unit_test.cpp)
target_link_libraries(image_unit_test PRIVATE swg_shared_image)
target_include_directories(image_unit_test PRIVATE ${SWG_IMGT_ROOT}/tests/foundation)
target_compile_features(image_unit_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(image_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME image_unit_test COMMAND image_unit_test)
set_tests_properties(image_unit_test PROPERTIES TIMEOUT 120)
