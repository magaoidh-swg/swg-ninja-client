# SMAA 1x on the Direct3D 9 plugin -- its generated tables, the CPU reference of its passes and its programs' bytecode.  Every test name starts with
# "dxv_sm_" (ctest -R ^dxv_sm_).  No GPU.
#   dxv_sm_unit      the area and search textures (shapes by hand, totals, the pixel-by-pixel search), the weight pass as the shader computes it against its
#                    definition, the reference on half planes and the synthetic picture
#   dxv_sm_shaders   Direct3d9SmaaShaders.h (fxc, checked in) not stale against its sources; the same source compiled through the plugin's in-process
#                    D3DCompiler_47 path; instruction slots below 512; disassembly / bytes compared and reported.  SKIP 77 without D3DCompiler_47.dll
#   dxv_sm_regen     scripts/build/Regen-SmaaShaders.ps1 -Check: the header is byte for byte what the SDK's fxc makes of the sources
#                    (catches a hand-edited or half-merged bytecode array, and a toolchain whose fxc changed).  SKIP 77 without fxc, or with another SDK's
# The no-error-dialog object of the test exes is attached here: this directory is added after tests/CMakeLists.txt's swg_attach_no_error_dialogs call.
if(TARGET swg_d3d9_smaa)
    add_executable(dxv_sm_unit_test smaa_unit_test.cpp)
    target_link_libraries(dxv_sm_unit_test PRIVATE swg_d3d9_smaa)
    target_sources(dxv_sm_unit_test PRIVATE $<TARGET_OBJECTS:swg_test_no_error_dialogs>)
    swg_target_warnings(dxv_sm_unit_test)
    add_test(NAME dxv_sm_unit COMMAND dxv_sm_unit_test)
    set_tests_properties(dxv_sm_unit PROPERTIES TIMEOUT 120)
endif()

if(TARGET swg_d3d9_smaa AND TARGET swg_hlsl_inprocess AND TARGET swg_d3d9_shader_cache)
    add_executable(dxv_sm_shaders_test smaa_shaders_test.cpp)
    target_link_libraries(dxv_sm_shaders_test PRIVATE swg_d3d9_smaa swg_hlsl_inprocess swg_d3d9_shader_cache)
    target_sources(dxv_sm_shaders_test PRIVATE $<TARGET_OBJECTS:swg_test_no_error_dialogs>)
    swg_target_warnings(dxv_sm_shaders_test)
    add_test(NAME dxv_sm_shaders COMMAND dxv_sm_shaders_test --source "${CMAKE_SOURCE_DIR}/src/client/graphics/Direct3d9")
    set_tests_properties(dxv_sm_shaders PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
endif()

find_program(SWG_SM_WINDOWS_POWERSHELL powershell.exe)
if(SWG_SM_WINDOWS_POWERSHELL)
    add_test(NAME dxv_sm_regen COMMAND "${SWG_SM_WINDOWS_POWERSHELL}" -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "${CMAKE_SOURCE_DIR}/scripts/build/Regen-SmaaShaders.ps1" -Check)
    set_tests_properties(dxv_sm_regen PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
endif()
