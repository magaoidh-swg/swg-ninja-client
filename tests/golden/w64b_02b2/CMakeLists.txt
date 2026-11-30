# tests/golden/w64b_02b2 -- the x87 sequences of the client's game / camera / space / UI code, inline assembly on x86 and ml64 on
# x64.  The test runs in the x86 and the x64 tree (ctest -R ^w64b_02b2_).
#   w64b_02b2_x87asm_unit_test                the machine state after the routines, independent oracles, the thread's word reaching them

add_executable(w64b_02b2_x87asm_unit_test w64b_02b2_x87asm_unit_test.cpp)
target_link_libraries(w64b_02b2_x87asm_unit_test PRIVATE swg_shared_math swg_shared_foundation_core)
if(MSVC)
    target_compile_options(w64b_02b2_x87asm_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
    target_compile_definitions(w64b_02b2_x87asm_unit_test PRIVATE NOMINMAX)
endif()
add_test(NAME w64b_02b2_x87asm_unit_test COMMAND w64b_02b2_x87asm_unit_test)
set_tests_properties(w64b_02b2_x87asm_unit_test PROPERTIES TIMEOUT 300 LABELS unit)
