# World / space / misc game messages: ship, missile and projectile messages, client path / AI debug /
# unstick / transform-debug, client effect and event messages, login-phase character messages, the server<->client
# block and the image designer / quest task / droid ObjController payloads.
# Integrated from src/shared/network/CMakeLists.txt (after swg_shared_network_messages and swg_shared_math exist).
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_shared_network_messages)
    message(FATAL_ERROR "src/shared/network/messages/world needs swg_shared_network_messages (src/shared/network)")
endif()
if(NOT TARGET swg_shared_math)
    message(FATAL_ERROR "src/shared/network/messages/world needs swg_shared_math: add_subdirectory(src/shared/math) first")
endif()

add_library(swg_shared_network_messages_world STATIC
    WorldMessageTypes.cpp
    ShipMessages.cpp
    WorldControllerMessages.cpp)
target_include_directories(swg_shared_network_messages_world PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_network_messages_world PUBLIC swg_shared_network_messages swg_shared_math)
target_compile_features(swg_shared_network_messages_world PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_network_messages_world PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
endif()
