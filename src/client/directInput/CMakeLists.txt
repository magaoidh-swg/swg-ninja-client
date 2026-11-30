# swg_client_directInput -- clientDirectInput (DirectInput 8 keyboard / mouse / joystick / force feedback)
# Top-level integration: add_subdirectory(src/shared/ioWin) and add_subdirectory(src/shared/utility) first, then
# add_subdirectory(src/client/directInput).
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_client_directInput CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_DI_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_DI_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_DI_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_ioWin)
    add_subdirectory(${SWG_DI_ROOT}/src/shared/ioWin ${CMAKE_BINARY_DIR}/src_shared_ioWin)
endif()
if(NOT TARGET swg_shared_utility)
    add_subdirectory(${SWG_DI_ROOT}/src/shared/utility ${CMAKE_BINARY_DIR}/src_shared_utility)
endif()

add_library(swg_client_directInput STATIC
    ConfigClientDirectInput.cpp
    DirectInput.cpp
    ForceFeedbackEffectTemplate.cpp
    ForceFeedbackEffectTemplateList.cpp
    SetupClientDirectInput.cpp)
target_include_directories(swg_client_directInput PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_client_directInput PUBLIC swg_shared_ioWin swg_shared_utility swg_shared_foundation_core swg_shared_file swg_shared_config user32)
target_compile_features(swg_client_directInput PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_directInput PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
