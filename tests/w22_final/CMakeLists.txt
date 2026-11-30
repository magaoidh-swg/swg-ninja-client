# Integration tests of the texture reference count.  One ctest regex selects them all:  ^w22_final_
#   w22_final_texture_race_test   Texture reference counts while a second thread pins named textures through the asynchronous loader's fetch function
#                                 (TextureList::asynchronousLoaderFetchNoCreate); guards the fix of Texture::release
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_client_graphics_core)
    message(FATAL_ERROR "tests/w22_final needs swg_client_graphics_core")
endif()

get_filename_component(SWG_W22F_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

add_executable(w22_final_texture_race_test w22_final_texture_race_test.cpp)
target_link_libraries(w22_final_texture_race_test PRIVATE swg_client_graphics_core swg_shared_foundation)
target_include_directories(w22_final_texture_race_test PRIVATE ${SWG_W22F_ROOT}/tests/clientGraphics ${SWG_W22F_ROOT}/src/client/graphics/ClientGraphics)
target_compile_definitions(w22_final_texture_race_test PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
if(MSVC)
    target_compile_options(w22_final_texture_race_test PRIVATE /W4 /utf-8)
endif()
add_test(NAME w22_final_texture_race_test COMMAND w22_final_texture_race_test)
set_tests_properties(w22_final_texture_race_test PROPERTIES TIMEOUT 300)
