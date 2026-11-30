# swg_shared_image -- sharedImage: Image, ImageFormat/ImageFormatList, TargaFormat, ImageManipulation (mipmaps), SetupSharedImage.
# Integrate from the top level with:   add_subdirectory(src/shared/image)   (after src/shared/diagnostics and src/shared/sharedFile)
cmake_minimum_required(VERSION 3.16)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_shared_image CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_IMG_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_IMG_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_IMG_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_file_bound)
    add_subdirectory(${SWG_IMG_ROOT}/src/shared/sharedFile ${CMAKE_BINARY_DIR}/src_shared_sharedFile)
endif()
if(NOT TARGET swg_shared_diagnostics)
    add_subdirectory(${SWG_IMG_ROOT}/src/shared/diagnostics ${CMAKE_BINARY_DIR}/src_shared_diagnostics)
endif()

if(NOT TARGET swg_shared_image)
    add_library(swg_shared_image STATIC
        Image.cpp
        ImageFormatList.cpp
        TargaFormat.cpp
        ImageManipulation.cpp
        SetupSharedImage.cpp)
    target_include_directories(swg_shared_image PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_shared_image PUBLIC swg_shared_file_bound swg_shared_diagnostics swg_shared_foundation_core swg_shared_foundation swg_shared_config)
    target_compile_features(swg_shared_image PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_shared_image PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
