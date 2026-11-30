# Tests of the cheaper x87 control word reads ([ClientImprovements] fastFpuControl).  Every test name starts with "w34_04_" (ctest -R ^w34_04_).
#   w34_04_x87_shadow_test        the shadow of the main thread's x87 control word (X87ControlWordShadow, X87Precision.h): exact after every writer of the exe, other
#                                 threads read the hardware, a DLL load switches it off (w34_04_fpu_dll sets 64 bits in its DllMain), verify mode finds an untold
#                                 change, the same results of Vector::normalize / Plane::findIntersection / Vector::inPolygon with the shadow on and off
cmake_minimum_required(VERSION 3.16)

function(swg_w3404_warnings target)
    if(COMMAND swg_target_warnings)
        swg_target_warnings(${target})
    elseif(MSVC)
        target_compile_options(${target} PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    target_compile_definitions(${target} PRIVATE NOMINMAX)
endfunction()

if(TARGET swg_shared_foundation_core AND TARGET swg_shared_math)
    add_library(w34_04_fpu_dll SHARED w34_04_fpu_dll.cpp)
    swg_w3404_warnings(w34_04_fpu_dll)
    add_executable(w34_04_x87_shadow_test w34_04_x87_shadow_test.cpp)
    target_link_libraries(w34_04_x87_shadow_test PRIVATE swg_shared_math swg_shared_foundation_core)
    add_dependencies(w34_04_x87_shadow_test w34_04_fpu_dll)
    swg_w3404_warnings(w34_04_x87_shadow_test)
    add_test(NAME w34_04_x87_shadow_test COMMAND w34_04_x87_shadow_test $<TARGET_FILE:w34_04_fpu_dll>)
    set_tests_properties(w34_04_x87_shadow_test PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
endif()
