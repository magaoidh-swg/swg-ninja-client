# The memory manager on x64.
#   w64b_03_stress      memory_x64_stress_test: the block managers (alignment, no overlap, contents, shared / private / maximum rules, session-shaped
#                       alloc / free patterns, empty leak report) and the replacement operator new (alignment, balanced counters); x86 and x64
add_executable(memory_x64_stress_test memory_x64_stress_test.cpp $<TARGET_OBJECTS:swg_shared_memory_operator_new>)
target_link_libraries(memory_x64_stress_test PRIVATE swg_shared_foundation_core swg_shared_memory)
if(MSVC)
    target_compile_options(memory_x64_stress_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
add_test(NAME w64b_03_stress COMMAND memory_x64_stress_test)
set_tests_properties(w64b_03_stress PROPERTIES TIMEOUT 300)
