# Tests of asynchronous loading and preloading.  Every test name starts with "w19_01_" (ctest -R ^w19_01_).
# Part of the top-level build: add_subdirectory in tests/CMakeLists.txt.
#   w19_01_loader_unit_test  no assets: the loader with a deterministic worker (an in-memory file system whose reads wait on a gate the test opens):
#                              install, add / fixUpFileName, the worker's resource / read / alreadyCached paths, processCallbacks (hand over, clear, release, the
#                              callbacks per frame key), remove, postponing above 8 MB, the enable counter, the thread priority; the client TreeFile's cached files and
#                              search cache; the client binding (ASYN through the client Iff, [SharedFile] through the client ConfigFile)
get_filename_component(SWG_W1901_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(TARGET swg_shared_asynchronous_loader_tree_file)
    add_executable(w19_01_loader_unit_test w19_01_loader_unit_test.cpp)
    target_link_libraries(w19_01_loader_unit_test PRIVATE swg_shared_asynchronous_loader_tree_file swg_shared_foundation_core swg_shared_config)
    target_include_directories(w19_01_loader_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SWG_W1901_ROOT}/tests/foundation)
    target_compile_definitions(w19_01_loader_unit_test PRIVATE NOMINMAX)
    target_compile_features(w19_01_loader_unit_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(w19_01_loader_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w19_01_loader_unit_test COMMAND w19_01_loader_unit_test WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(w19_01_loader_unit_test PROPERTIES TIMEOUT 300)
endif()
