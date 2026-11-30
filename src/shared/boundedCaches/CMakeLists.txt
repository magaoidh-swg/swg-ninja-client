# swg_shared_bounded_caches: the [ClientImprovements] boundedCaches switch of the long session memory growth fixes (BoundedCaches.h).
# ORIGINAL DESIGN: an improvement of the reconstructed client, no original counterpart.
cmake_minimum_required(VERSION 3.16)

add_library(swg_shared_bounded_caches STATIC BoundedCaches.cpp)
target_include_directories(swg_shared_bounded_caches PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_shared_bounded_caches PUBLIC swg_shared_config swg_shared_client_improvements)
target_compile_features(swg_shared_bounded_caches PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_shared_bounded_caches PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
