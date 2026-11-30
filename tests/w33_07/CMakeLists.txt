# Tests of the anisotropic filtering ([ClientImprovements] anisotropicFiltering).  Every test name starts with "w33_07_" (ctest -R ^w33_07_).  Part of the
# top-level build: add_subdirectory in tests/CMakeLists.txt.
#   w33_07_anisotropic_unit_test   the rule (src/client/graphics/Direct3d9/AnisotropicFiltering.h): levelFor (key, master switch, device caps), classify on stages
#                                  that differ in one fact each, the precedence of the verdicts
if(TARGET swg_d3d9_anisotropic_filtering)
    add_executable(w33_07_anisotropic_unit_test w33_07_anisotropic_unit_test.cpp)
    target_link_libraries(w33_07_anisotropic_unit_test PRIVATE swg_d3d9_anisotropic_filtering)
    target_compile_features(w33_07_anisotropic_unit_test PRIVATE cxx_std_17)
    swg_target_warnings(w33_07_anisotropic_unit_test)
    add_test(NAME w33_07_anisotropic_unit_test COMMAND w33_07_anisotropic_unit_test)
    set_tests_properties(w33_07_anisotropic_unit_test PROPERTIES TIMEOUT 60)
endif()
