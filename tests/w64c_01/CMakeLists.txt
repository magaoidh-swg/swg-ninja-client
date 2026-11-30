# Tests of the client libraries on x64.  One ctest regex selects them all:  ^w64c_01_
#   w64c_01_client_x64_test   the DPVS bridge on x64 (x64: bound to the reconstruction), the SWG_CTX_* register names, the DirectInput record sizes;
#                             x86 and x64 (the x64-only part is compiled out on x86)
if(NOT TARGET swg_client_dpvs)
    return()
endif()
add_executable(w64c_01_client_x64_test w64c_01_client_x64_test.cpp)
target_link_libraries(w64c_01_client_x64_test PRIVATE swg_client_dpvs swg_shared_foundation_core)
target_compile_features(w64c_01_client_x64_test PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(w64c_01_client_x64_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w64c_01_client_x64_test COMMAND w64c_01_client_x64_test)
set_tests_properties(w64c_01_client_x64_test PROPERTIES TIMEOUT 120)
