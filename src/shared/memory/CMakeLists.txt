# sharedMemoryManager: the MemoryManager counters and limit the game reads (getLimit, setLimit, getCurrentNumberOfBytesAllocated, the
# allocate / free bookkeeping), the replacement global operator new / delete that feeds them (an OBJECT library: linked into the executables that
# want the counters, SwgClient and the tests), and the CRT debug heap checks of the teardown soak (DebugHeapCheck, not in the original).
cmake_minimum_required(VERSION 3.16)

add_library(swg_shared_memory STATIC MemoryManager.cpp DebugHeapCheck.cpp)
target_include_directories(swg_shared_memory PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(swg_shared_memory PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_memory PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()

add_library(swg_shared_memory_operator_new OBJECT MemoryManagerOperatorNew.cpp)
target_link_libraries(swg_shared_memory_operator_new PUBLIC swg_shared_memory)
target_compile_features(swg_shared_memory_operator_new PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_memory_operator_new PRIVATE /W4 /utf-8)
endif()
