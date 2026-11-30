# swg_shared_localization -- StringId, LocalizedString, LocalizedStringTable (.stf), LocalizationManager.
# Top-level integration: add_subdirectory(src/shared/unicode) then add_subdirectory(src/shared/localization)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_shared_localization CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_LOC_LIB_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
if(NOT TARGET swg_shared_file)
    add_subdirectory(${SWG_LOC_LIB_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_unicode)
    add_subdirectory(${SWG_LOC_LIB_ROOT}/src/shared/unicode ${CMAKE_BINARY_DIR}/src_shared_unicode)
endif()

if(NOT TARGET swg_shared_abstract_file)
    add_subdirectory(${SWG_LOC_LIB_ROOT}/src/shared/sharedFile/abstractFile ${CMAKE_BINARY_DIR}/src_shared_abstractfile)
endif()

if(NOT TARGET swg_shared_localization)
    add_library(swg_shared_localization STATIC
        StringId.cpp
        LocalizedString.cpp
        LocalizedStringTable.cpp
        LocalizationManager.cpp
        TreeFileFactory.cpp)
    target_include_directories(swg_shared_localization PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_shared_localization PUBLIC swg_shared_unicode swg_shared_file swg_shared_abstract_file)
    target_compile_features(swg_shared_localization PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_shared_localization PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
