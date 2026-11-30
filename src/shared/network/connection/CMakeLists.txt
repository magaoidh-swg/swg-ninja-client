# swg_shared_network_connection -- sharedNetwork: Connection, NetworkHandler, Service, Address, Sock/UdpSock, deferred sends,
# ManagerHandler/ConnectionHandler and the UdpLibraryMT layer (UdpManagerMT/UdpConnectionMT/Events) over the repository's UdpLibrary.
# Top-level integration
#   add_subdirectory(src/shared/network/connection)   (after src/shared/network, src/shared/foundation and src/shared/messageDispatch)
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(swg_shared_network_connection CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

get_filename_component(SWG_NC_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
if(NOT TARGET swg_shared_foundation)
    add_subdirectory(${SWG_NC_ROOT}/src/shared ${CMAKE_BINARY_DIR}/src_shared)
endif()
if(NOT TARGET swg_shared_foundation_core)
    add_subdirectory(${SWG_NC_ROOT}/src/shared/foundation ${CMAKE_BINARY_DIR}/src_shared_foundation)
endif()
if(NOT TARGET swg_shared_network)
    add_subdirectory(${SWG_NC_ROOT}/src/shared/network ${CMAKE_BINARY_DIR}/src_shared_network)
endif()
if(NOT TARGET swg_shared_message_dispatch)
    add_subdirectory(${SWG_NC_ROOT}/src/shared/messageDispatch ${CMAKE_BINARY_DIR}/src_shared_messageDispatch)
endif()

if(NOT TARGET swg_shared_network_connection)
    add_library(swg_shared_network_connection STATIC
        NetworkSupport.cpp
        ConfigSharedNetwork.cpp
        NetworkSetupData.cpp
        SetupSharedNetwork.cpp
        Address.cpp
        Sock.cpp
        UdpSock.cpp
        LogicalPacket.cpp
        UdpLibraryMT.cpp
        UdpManagerMT.cpp
        UdpConnectionMT.cpp
        UdpHandlerMT.cpp
        UdpMiscMT.cpp
        Events.cpp
        ManagerHandler.cpp
        ConnectionHandler.cpp
        DeferredSend.cpp
        TcpClient.cpp
        Connection.cpp
        NetworkHandler.cpp
        Service.cpp)
    target_include_directories(swg_shared_network_connection PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(swg_shared_network_connection PUBLIC
        swg_shared_network swg_shared_archive swg_shared_foundation_core swg_shared_config swg_shared_debug swg_shared_message_dispatch ws2_32 mswsock)
    target_compile_features(swg_shared_network_connection PUBLIC cxx_std_17)
    if(MSVC)
        target_compile_options(swg_shared_network_connection PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /D_WINSOCK_DEPRECATED_NO_WARNINGS /utf-8)
    endif()
endif()
