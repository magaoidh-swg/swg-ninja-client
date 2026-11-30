# Client ping session (CuiLoginManager ping): standalone UDP ping client.
cmake_minimum_required(VERSION 3.16)
add_library(swg_shared_ping STATIC PingClient.cpp)
target_include_directories(swg_shared_ping PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_ping PUBLIC ws2_32)
target_compile_features(swg_shared_ping PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_ping PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /D_WINSOCK_DEPRECATED_NO_WARNINGS)
endif()
