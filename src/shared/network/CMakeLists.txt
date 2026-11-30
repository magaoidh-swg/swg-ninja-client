# Network libraries (SOE UdpLibrary client + Archive serialization + GameNetworkMessage layer).
# Integrate from the top level with:   add_subdirectory(src/shared/network)   (after add_subdirectory(src/shared))
# Requires the targets swg_shared_foundation (Crc) and swg_shared_file (Inflate) from src/shared/CMakeLists.txt.
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_shared_foundation OR NOT TARGET swg_shared_file)
    message(FATAL_ERROR "src/shared/network needs swg_shared_foundation and swg_shared_file: add_subdirectory(src/shared) first")
endif()

add_library(swg_shared_archive STATIC
    archive/ByteStream.cpp
    archive/AutoByteStream.cpp)
target_include_directories(swg_shared_archive PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/archive)
target_compile_features(swg_shared_archive PUBLIC cxx_std_17)

add_library(swg_shared_network STATIC
    UdpLibrary/UdpMisc.cpp
    UdpLibrary/ZlibCompressor.cpp
    UdpLibrary/UdpCodec.cpp
    UdpLibrary/UdpReliableChannel.cpp
    UdpLibrary/UdpConnection.cpp
    UdpLibrary/UdpManager.cpp)
target_include_directories(swg_shared_network PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/UdpLibrary)
target_link_libraries(swg_shared_network PUBLIC swg_shared_file ws2_32)
target_compile_features(swg_shared_network PUBLIC cxx_std_17)

add_library(swg_shared_network_messages STATIC
    networkMessages/GameNetworkMessage.cpp
    networkMessages/GameNetworkMessageDispatcher.cpp
    networkMessages/GameNetworkConnection.cpp
    networkMessages/LoginMessages.cpp
    networkMessages/ClientLoginMessages.cpp
    networkMessages/GameMessageTypes.cpp
    networkMessages/ObjControllerMessages.cpp
    networkMessages/BaselineMessages.cpp)
target_include_directories(swg_shared_network_messages PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/networkMessages)
target_link_libraries(swg_shared_network_messages PUBLIC swg_shared_archive swg_shared_network swg_shared_foundation)

# ObjController payload classes (b05); mutually dependent with swg_shared_network_messages
add_subdirectory(messages/controller)
# commerce / customer-service / survey / consent messages
add_subdirectory(messages/commerce)

if(MSVC)
    foreach(t swg_shared_archive swg_shared_network swg_shared_network_messages)
        target_compile_options(${t} PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /D_WINSOCK_DEPRECATED_NO_WARNINGS)
    endforeach()
endif()

# World / space / misc message classes; needs sharedMath (Vector, Transform, Quaternion) for the packed ship values.
if(TARGET swg_shared_math)
    add_subdirectory(messages/world)
endif()
# client ping session
add_subdirectory(ping)
