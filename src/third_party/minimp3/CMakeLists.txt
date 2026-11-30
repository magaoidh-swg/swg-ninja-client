# swg_third_party_minimp3 -- the vendored minimp3 decoder (CC0, see README.md), header only.  Used by src/client/audio/backend.
cmake_minimum_required(VERSION 3.16)
add_library(swg_third_party_minimp3 INTERFACE)
target_include_directories(swg_third_party_minimp3 INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
