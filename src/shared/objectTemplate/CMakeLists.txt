# Object template core: DataResource(List), CrcStringTable, ObjectTemplate(List), template parameter types.
# Integrate from the top level with (after add_subdirectory(src/shared)):
#     add_subdirectory(src/shared/objectTemplate)
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_shared_file OR NOT TARGET swg_shared_foundation OR NOT TARGET swg_shared_debug OR NOT TARGET swg_shared_foundation_core)
    message(FATAL_ERROR "src/shared/objectTemplate needs swg_shared_file, swg_shared_foundation, swg_shared_debug and swg_shared_foundation_core: add_subdirectory(src/shared) and add_subdirectory(src/shared/foundation) first")
endif()

if(NOT TARGET swg_shared_random)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()

add_library(swg_shared_object_template STATIC
    ObjectTemplateSupport.cpp
    DataResource.cpp
    CrcStringTable.cpp
    TemplateParameter.cpp
    TemplateLoadHelpers.cpp
    ObjectTemplate.cpp
    ObjectTemplateList.cpp)
target_include_directories(swg_shared_object_template PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_object_template PUBLIC swg_shared_random swg_shared_foundation_core swg_shared_file swg_shared_foundation swg_shared_debug)
target_compile_features(swg_shared_object_template PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_object_template PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
