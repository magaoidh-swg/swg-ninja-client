# tests/golden/w64b_02a -- the x87 routines of the shared libraries, inline assembly on x86 and ml64 on x64.
# The test runs in the x86 and the x64 tree (ctest -R ^w64b_02a_).
#   w64b_02a_x87asm_unit_test             the machine state after the routines (empty x87 stack, the caller's control word), the thread's word reaching
#                                         them, X87Instructions.h equal to the product's blocks, GroundLoadWork's workers.  The check of the terrain
#                                         generator's precision guard needs a game installation (--client <dir>) and is skipped without one.
get_filename_component(SWG_W64B02A_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)

if(TARGET swg_shared_math AND TARGET swg_shared_terrain AND TARGET swg_shared_ground_load_work)
    add_executable(w64b_02a_x87asm_unit_test w64b_02a_x87asm_unit_test.cpp)
    target_link_libraries(w64b_02a_x87asm_unit_test PRIVATE swg_shared_math swg_shared_terrain swg_shared_ground_load_work swg_shared_file swg_shared_config
                          swg_shared_foundation)
    target_include_directories(w64b_02a_x87asm_unit_test PRIVATE ${SWG_W64B02A_ROOT}/src/shared/objectDynamics ${SWG_W64B02A_ROOT}/src/client/terrain)
    if(MSVC)
        target_compile_options(w64b_02a_x87asm_unit_test PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
        target_compile_definitions(w64b_02a_x87asm_unit_test PRIVATE NOMINMAX)
    endif()
    add_test(NAME w64b_02a_x87asm_unit_test COMMAND w64b_02a_x87asm_unit_test)
    set_tests_properties(w64b_02a_x87asm_unit_test PROPERTIES TIMEOUT 300)
endif()
