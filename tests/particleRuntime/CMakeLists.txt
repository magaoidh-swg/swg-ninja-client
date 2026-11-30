# clientParticle runtime tests.  Built from the top level build (tests/CMakeLists.txt adds this directory):
#   cmake --build build/x86-release --target particle_runtime_unit_test
#   ctest -R particle_runtime
#
#   particle_runtime_unit_test   behaviour tests of the runtime (pools, lifetimes, lodBias, orientation vectors, group looping ...) on hand-built effects
cmake_minimum_required(VERSION 3.16)

add_executable(particle_runtime_unit_test particle_runtime_unit_test.cpp)
target_include_directories(particle_runtime_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/tests/particle ${CMAKE_SOURCE_DIR}/tests/common ${CMAKE_SOURCE_DIR}/tests/clientGraphics)
target_compile_definitions(particle_runtime_unit_test PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
target_link_libraries(particle_runtime_unit_test PRIVATE swg_client_particle_runtime swg_client_particle_template swg_client_shader swg_client_audio)
if(MSVC)
    target_compile_options(particle_runtime_unit_test PRIVATE /W4 /utf-8)
endif()
target_link_options(particle_runtime_unit_test PRIVATE /MAP)
add_test(NAME particle_runtime_unit_test COMMAND particle_runtime_unit_test)
