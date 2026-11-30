# Tests of the particle description classes.  One regex selects them: ctest -R "^w24_03_".
#   w24_03_unit_test    asset free behaviour tests of ParticleEmitterDescription (defaults, initializeDefault, copy, assignment), ParticleDescription / the mesh
#                       description and the lightning template (expectations from the original constructors)
# As part of the top-level build: add_subdirectory(src/client/particle/template) first, then add_subdirectory(tests/w24_03) (from tests/CMakeLists.txt).
cmake_minimum_required(VERSION 3.16)

if(NOT TARGET swg_client_particle_template)
    message(FATAL_ERROR "tests/w24_03 needs swg_client_particle_template (add_subdirectory(src/client/particle/template) first)")
endif()

enable_testing()

add_executable(w24_03_unit_test w24_03_unit_test.cpp)
target_link_libraries(w24_03_unit_test PRIVATE swg_client_particle_template)
target_compile_definitions(w24_03_unit_test PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
target_compile_features(w24_03_unit_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(w24_03_unit_test PRIVATE /W4 /utf-8)
endif()
add_test(NAME w24_03_unit_test COMMAND w24_03_unit_test)
set_tests_properties(w24_03_unit_test PROPERTIES TIMEOUT 120)
