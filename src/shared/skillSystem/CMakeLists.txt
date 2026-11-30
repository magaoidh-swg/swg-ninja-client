# swg_shared_skill_system -- sharedSkillSystem (SkillManager / SkillObject) + narrow-string helpers shared with sharedGame data.
# Top-level integration: add_subdirectory(src/shared/skillSystem) after add_subdirectory(src/shared/utility) and src/shared/unicode.
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_shared_skill_system CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_SS_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_SS_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_SS_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_random)   # src/shared/terrain (pulled in by src/shared) links it
    add_subdirectory(${SWG_SS_ROOT}/src/shared/random ${CMAKE_BINARY_DIR}/src_shared_random)
endif()
if(NOT TARGET swg_shared_utility)
    add_subdirectory(${SWG_SS_ROOT}/src/shared/utility ${CMAKE_BINARY_DIR}/src_shared_utility)
endif()

if(NOT TARGET swg_shared_unicode)   # GameDataText's narrow getFirstToken / getTrim / toLower / toUpper
    add_subdirectory(${SWG_SS_ROOT}/src/shared/unicode ${CMAKE_BINARY_DIR}/src_shared_unicode)
endif()

add_library(swg_shared_skill_system STATIC
    SkillObject.cpp
    SkillManager.cpp)
target_include_directories(swg_shared_skill_system PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_skill_system PUBLIC swg_shared_unicode swg_shared_utility swg_shared_foundation_core swg_shared_file swg_shared_foundation)
target_compile_features(swg_shared_skill_system PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_skill_system PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
endif()
