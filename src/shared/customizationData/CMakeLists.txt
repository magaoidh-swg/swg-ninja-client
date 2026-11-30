# swg_shared_customization_data -- sharedObject customization data: CustomizationData (+ Local/Remote directories), the CustomizationVariable family
# (RangedInt / BasicRangedInt / PaletteColor).  CustomizationDataProperty is the sharedObject class of src/shared/object; its
# CustomizationData calls go through the ObjectExternals hooks that CustomizationData::install binds.
# Top-level: add_subdirectory(src/shared/customizationData) after src/shared/object.
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_shared_customization_data CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_CD_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
if(NOT TARGET swg_shared_object)
    add_subdirectory(${SWG_CD_ROOT}/src/shared/object ${CMAKE_BINARY_DIR}/src_shared_object)
endif()

if(NOT TARGET swg_shared_customization_data)
    add_library(swg_shared_customization_data STATIC
        CustomizationVariable.cpp
        RangedIntCustomizationVariable.cpp
        BasicRangedIntCustomizationVariable.cpp
        PaletteColorCustomizationVariable.cpp
        CustomizationData.cpp
        CustomizationDataDirectory.cpp)
    target_include_directories(swg_shared_customization_data PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_shared_customization_data PUBLIC swg_shared_object swg_shared_customization swg_shared_math swg_shared_foundation_core)
    target_compile_features(swg_shared_customization_data PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_shared_customization_data PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
