# the asynchronous loader, shared by both file libraries.
#   swg_shared_asynchronous_loader  AsynchronousLoader, ConfigSharedFile, the SharedFileConfig source and
#                                            heap helpers of ../SharedFileSupport.h, TreeFileName::fixUp.  No TreeFile / Iff: the file calls go
#                                            through AsynchronousLoader::FileSystem.  Its include directory holds only this directory's headers, so linking
#                                            it never exposes the bound ../TreeFile.h / ../Iff.h next to src/shared/file's.
#   swg_shared_asynchronous_loader_tree_file the binding to the client's TreeFile / Iff / ConfigFile (src/shared/file/AsynchronousLoaderTreeFile.cpp).
# The binding to the binary-bound TreeFile (../AsynchronousLoaderSharedFile.cpp) is part of swg_shared_file_bound.
cmake_minimum_required(VERSION 3.16)

get_filename_component(SWG_AL_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_AL_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()

if(NOT TARGET swg_shared_asynchronous_loader)
    add_library(swg_shared_asynchronous_loader STATIC
        AsynchronousLoader.cpp
        ConfigSharedFile.cpp
        SharedFileConfig.cpp
        TreeFileName.cpp)
    target_include_directories(swg_shared_asynchronous_loader PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_shared_asynchronous_loader PUBLIC swg_shared_foundation_core)
    target_compile_features(swg_shared_asynchronous_loader PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_shared_asynchronous_loader PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()

if(NOT TARGET swg_shared_asynchronous_loader_tree_file AND TARGET swg_shared_file AND TARGET swg_shared_config)
    add_library(swg_shared_asynchronous_loader_tree_file STATIC ${SWG_AL_ROOT}/src/shared/file/AsynchronousLoaderTreeFile.cpp)
    target_include_directories(swg_shared_asynchronous_loader_tree_file PUBLIC ${SWG_AL_ROOT}/src/shared/file)
    target_link_libraries(swg_shared_asynchronous_loader_tree_file PUBLIC swg_shared_asynchronous_loader swg_shared_file swg_shared_config)
    target_compile_features(swg_shared_asynchronous_loader_tree_file PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_shared_asynchronous_loader_tree_file PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
