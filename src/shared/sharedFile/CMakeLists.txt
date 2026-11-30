# swg_shared_file_bound -- the sharedFile library that follows the original implementation (including the
# fileInterface AbstractFile/StdioFile): TreeFile + SearchNode family, Iff, FileStreamer(+File/Thread),
# FileStreamerFile, ZlibFile, MemoryFile, IndentedFileWriter, SetupSharedFile and the asynchronous loader binding (AsynchronousLoaderSharedFile;
# the loader itself and ConfigSharedFile are in asynchronousLoader/, shared with the client file library).
#
# NOTE: this target defines the SAME class names as the empirical library src/shared/file (swg_shared_file: Iff, TreeFile).
# Do not link both into one binary until the consumers are migrated (planned later step); the repository's other libraries
# that link swg_shared_file keep doing so unchanged.
# Integrate from the top level with:   add_subdirectory(src/shared/sharedFile)   (after add_subdirectory(src/shared/foundation))
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_shared_file_bound CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_SF_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_SF_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_SF_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()

# The strict IFF reader (header-only templates over an Iff type): the one implementation behind CollisionIff, SkelIff and ApprIff.  It lives in its own
# directory so that adding its include path never exposes this directory's Iff.h next to the empirical src/shared/file/Iff.h.
if(NOT TARGET swg_shared_strict_iff)
    add_library(swg_shared_strict_iff INTERFACE)
    target_include_directories(swg_shared_strict_iff INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/strict)
    target_link_libraries(swg_shared_strict_iff INTERFACE swg_shared_foundation_core)
endif()

if(NOT TARGET swg_shared_abstract_file)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/abstractFile ${CMAKE_BINARY_DIR}/src_shared_abstractfile)
endif()

# the asynchronous loader, ConfigSharedFile and the SharedFileConfig source live in asynchronousLoader/ (swg_shared_asynchronous_loader), which
# both file libraries link; AsynchronousLoaderSharedFile.cpp binds the loader's file calls to this library's TreeFile / Iff.
if(NOT TARGET swg_shared_asynchronous_loader)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/asynchronousLoader ${CMAKE_CURRENT_BINARY_DIR}/asynchronousLoader)
endif()

if(NOT TARGET swg_shared_file_bound)
    add_library(swg_shared_file_bound STATIC
        SharedFileSupport.cpp
        FileStreamer.cpp
        FileClasses.cpp
        TreeFile.cpp
        Iff.cpp
        IndentedFileWriter.cpp
        FileNameUtils.cpp
        SetupSharedFile.cpp
        AsynchronousLoaderSharedFile.cpp
        ../file/Inflate.cpp)
    target_include_directories(swg_shared_file_bound PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../unicode)
    target_link_libraries(swg_shared_file_bound PUBLIC swg_shared_abstract_file swg_shared_foundation_core swg_shared_asynchronous_loader)
    target_compile_features(swg_shared_file_bound PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_shared_file_bound PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
