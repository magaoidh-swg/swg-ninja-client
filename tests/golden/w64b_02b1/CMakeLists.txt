# tests/golden/w64b_02b1 -- the x87 blocks of the client libraries (particles, sky, water, sun tracking, fading text, force field
# bloom, special support), inline assembly on x86 and ml64 on x64.  The test runs in the x86 and the x64 tree (ctest -R ^w64b_02b1_).
#   w64b_02b1_clientasm_unit_test             the machine state after the routines, the thread's word reaching them, independent arithmetic
get_filename_component(SWG_W64B02B1_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)

if(TARGET swg_shared_foundation_core)
    add_executable(w64b_02b1_clientasm_unit_test w64b_02b1_clientasm_unit_test.cpp)
    target_link_libraries(w64b_02b1_clientasm_unit_test PRIVATE swg_shared_foundation_core)
    target_include_directories(w64b_02b1_clientasm_unit_test PRIVATE ${SWG_W64B02B1_ROOT}/src/client/x87)
    swg_use_client_x87(w64b_02b1_clientasm_unit_test)
    if(MSVC)
        target_compile_options(w64b_02b1_clientasm_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    endif()
    add_test(NAME w64b_02b1_clientasm_unit_test COMMAND w64b_02b1_clientasm_unit_test)
    set_tests_properties(w64b_02b1_clientasm_unit_test PROPERTIES TIMEOUT 300)
endif()
