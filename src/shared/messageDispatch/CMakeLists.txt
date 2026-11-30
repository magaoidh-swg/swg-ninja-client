# swg_shared_message_dispatch -- sharedMessageDispatch: Emitter, Receiver, MessageManager, Message, Transceiver / Callback.
# Top-level integration: add_subdirectory(src/shared/messageDispatch)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_shared_message_dispatch CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_MD_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_MD_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()

if(NOT TARGET swg_shared_message_dispatch)
    add_library(swg_shared_message_dispatch STATIC
        Message.cpp
        Emitter.cpp
        Receiver.cpp
        MessageManager.cpp
        Transceiver.cpp)
    target_include_directories(swg_shared_message_dispatch PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_shared_message_dispatch PUBLIC swg_shared_foundation)
    target_compile_features(swg_shared_message_dispatch PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_shared_message_dispatch PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
endif()
