# tests/x87Precision -- the x87 control word on x64, a software word (src/shared/foundation/X87Precision.h, FloatingPointUnit.cpp).
# Every test name starts with "w64b_01_" (ctest -R ^w64b_01_); the test runs in the x86 and the x64 tree.
#   w64b_01_x87_word_test          unit test of the word: the same checks on both architectures (x86: the hardware word, x64: the software word) -- start word,
#                                  set / read of every word, the per-thread value, setPrecision / PrecisionScope, the Rounder, FloatingPointUnit, the shadow,
#                                  the C runtime encoding; on x86 also the model against the hardware and the C runtime themselves (fldcw / fnstcw,
#                                  __control87_2, _control87, _controlfp_s with _MCW_PC)
cmake_minimum_required(VERSION 3.16)

if(TARGET swg_shared_foundation_core)
    add_executable(w64b_01_x87_word_test w64b_01_x87_word_test.cpp)
    target_link_libraries(w64b_01_x87_word_test PRIVATE swg_shared_foundation_core)
    if(MSVC)
        target_compile_options(w64b_01_x87_word_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
        target_compile_definitions(w64b_01_x87_word_test PRIVATE NOMINMAX)
    endif()
    add_test(NAME w64b_01_x87_word_test COMMAND w64b_01_x87_word_test)
    set_tests_properties(w64b_01_x87_word_test PROPERTIES TIMEOUT 120)
endif()
