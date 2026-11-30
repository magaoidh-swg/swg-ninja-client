# Tests of the shared [ClientImprovements] reader.  Every test name starts with "w31_final_" (ctest -R ^w31_final_).
#   w31_final_client_improvements_test   the shared [ClientImprovements] reader (src/shared/clientImprovements): defaults, enabled=0, the keys, the readers of
#                                        the improvements and the plugin's reads through the exe's export agree, the SWG_CLIENT_IMPROVEMENTS test switch;
#                                        framePacing / frameRateLimit and HighFrameRate::readSettings, the SWG_CLIENT_FRAME_RATE_LIMIT switch;
#                                        anisotropicFiltering (the exe's reader and the plugin's reads + AnisotropicFiltering::levelFor)
cmake_minimum_required(VERSION 3.16)

add_executable(w31_final_client_improvements_test w31_final_client_improvements_test.cpp)
target_link_libraries(w31_final_client_improvements_test PRIVATE swg_shared_client_improvements swg_shared_bounded_caches swg_shared_file_parallel_loading
                      swg_client_graphics swg_shared_config swg_shared_foundation_core swg_d3d9_anisotropic_filtering
                      swg_shared_fast_collision)   # FastCollision::readSetting / configure
target_compile_features(w31_final_client_improvements_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(w31_final_client_improvements_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w31_final_client_improvements_test COMMAND w31_final_client_improvements_test)
set_tests_properties(w31_final_client_improvements_test PROPERTIES TIMEOUT 120)
