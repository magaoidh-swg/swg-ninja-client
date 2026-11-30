# Chat / persistent-message / chat-room / SUI message tests.  Standalone:
#   cmake -S tests/chatMessages -B build/chatMessages -G Ninja -DCMAKE_BUILD_TYPE=Release   (after dot-sourcing scripts\setup\Enter-DevEnv.ps1)
#   cmake --build build/chatMessages && ctest --test-dir build/chatMessages --output-on-failure
# As part of the top-level build: add_subdirectory(src/shared/network/messages/chat), add_subdirectory(tests/chatMessages).
#
# chat_messages_unit_test   expected bytes assembled with an independent encoder + Core3's message-type constants
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_chat_messages_tests CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_CMT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
if(NOT TARGET swg_shared_network_messages_chat)
    add_subdirectory(${SWG_CMT_ROOT}/src/shared/network/messages/chat ${CMAKE_BINARY_DIR}/src_chat_messages)
endif()

enable_testing()

add_executable(chat_messages_unit_test chat_messages_unit_test.cpp)
target_link_libraries(chat_messages_unit_test PRIVATE swg_shared_network_messages_chat)
target_compile_options(chat_messages_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
add_test(NAME chat_messages_unit_test COMMAND chat_messages_unit_test)
set_tests_properties(chat_messages_unit_test PROPERTIES TIMEOUT 120)
