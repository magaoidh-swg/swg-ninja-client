# swg_shared_file_parallel_loading: the faster loading of the client's TreeFile (src/shared/file/TreeFile.cpp)
#   ParallelLoadingOptions   the [ClientImprovements] keys (enabled, parallelLoading and its sub-keys)
#   LooseFileIndex           the loose files of the client directory without a file system probe per lookup (a change notification keeps it exact)
#   NameHashTable            one hash index over the names of every mounted archive, in the TreeFile's search order
#   MappedFile               the archives read through a bounded cache of memory-mapped views (32-bit address space: never a whole archive)
#   LoadingWorkerPool        the worker threads that inflate the asynchronous loader's files and read the incoming scene's files ahead
#   AssetReferenceScanner    the file names an IFF file refers to (for the read-ahead; the loaders themselves are never run on a worker)
# An improvement, not a reconstruction: no original counterpart.  [ClientImprovements] parallelLoading=0 (or
# enabled=0) leaves every v1.0 code path of the TreeFile as it was.
# Top-level integration: add_subdirectory(src/shared/file/parallelLoading) after add_subdirectory(src/shared) (this file links swg_shared_file to the library).
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_shared_file OR NOT TARGET swg_shared_config)
    message(FATAL_ERROR "src/shared/file/parallelLoading needs swg_shared_file and swg_shared_config (add it after src/shared)")
endif()

add_library(swg_shared_file_parallel_loading STATIC
    ParallelLoadingOptions.cpp
    LooseFileIndex.cpp
    NameHashTable.cpp
    MappedFile.cpp
    LoadingWorkerPool.cpp
    AssetReferenceScanner.cpp)
target_include_directories(swg_shared_file_parallel_loading PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_file_parallel_loading PUBLIC swg_shared_config swg_shared_client_improvements)
target_compile_features(swg_shared_file_parallel_loading PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_file_parallel_loading PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

# the client's TreeFile uses the library on its improved path
target_link_libraries(swg_shared_file PUBLIC swg_shared_file_parallel_loading)
