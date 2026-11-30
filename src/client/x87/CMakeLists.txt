# swg_client_x87 -- the x87 sequences of the client libraries (particles, sky, water, sun tracking, fading text, force field,
# bloom, special support ...) as ml64 routines for x64 (ClientX87.h declares them; ClientX87_x64.asm holds them).  They compute under the thread's software
# x87 word.  x64 only: on x86 the product files keep their inline assembly and ClientX87.h holds verbatim copies of the blocks for tests.
# Added by swg_use_client_x87 (cmake/SwgClientX87.cmake) from the libraries that need it.
cmake_minimum_required(VERSION 3.16)
include_guard(GLOBAL)
if(NOT SWG_ARCH STREQUAL "x64")
    return()
endif()
if(NOT TARGET swg_shared_foundation_core)
    get_filename_component(SWG_CX87_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
    add_subdirectory(${SWG_CX87_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
add_library(swg_client_x87 STATIC ClientX87.h)
set_target_properties(swg_client_x87 PROPERTIES LINKER_LANGUAGE CXX)
swg_target_x87_asm(swg_client_x87 ClientX87_x64.asm)
target_include_directories(swg_client_x87 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_x87 PUBLIC swg_shared_foundation_core)
target_compile_features(swg_client_x87 PUBLIC cxx_std_17)
