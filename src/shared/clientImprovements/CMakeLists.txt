# swg_shared_client_improvements: the one exe-side reader of the [ClientImprovements] section (ClientImprovements.h) that
# gpuSkinning, parallelLoading and boundedCaches share, the SWG_CLIENT_IMPROVEMENTS test switch and the start-up log line.
# New code: an improvement of the client, no original counterpart.
cmake_minimum_required(VERSION 3.16)

add_library(swg_shared_client_improvements STATIC ClientImprovements.cpp)
target_include_directories(swg_shared_client_improvements PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_client_improvements PUBLIC swg_shared_config)
target_compile_features(swg_shared_client_improvements PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_client_improvements PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
