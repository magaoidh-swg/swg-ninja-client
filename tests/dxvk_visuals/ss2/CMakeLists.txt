# The programs of [ClientImprovements] shadowSoftness in the Direct3D 9 plugin: the soft passes (Direct3d9SoftShadowPasses.h) and their bytecode
# (Direct3d9SoftShadowsShaders.h).  Every test is named dxv_ss2_* (ctest -R "^dxv_ss2_").  No GPU.
#   dxv_ss2_shaders   the checked-in bytecode is not stale against Direct3d9SoftShadows.hlsl; 20 programs in order; version / end tokens;
#                     no program reads a constant register it does not define; the same source through the system's D3DCompiler_47 (slots < 512,
#                     bytes / instructions reported).  SKIP 77 without D3DCompiler_47.dll
#   dxv_ss2_regen     scripts/build/Regen-SoftShadowShaders.ps1 -Check: the header is byte for byte what the SDK's fxc makes.  SKIP 77 without fxc
if(NOT TARGET swg_d3d9_soft_shadows)
    return()
endif()

if(TARGET swg_hlsl_inprocess AND TARGET swg_d3d9_shader_cache)
    add_executable(dxv_ss2_shaders_test dxv_ss2_shaders_test.cpp)
    target_link_libraries(dxv_ss2_shaders_test PRIVATE swg_d3d9_soft_shadows swg_hlsl_inprocess swg_d3d9_shader_cache)
    target_sources(dxv_ss2_shaders_test PRIVATE $<TARGET_OBJECTS:swg_test_no_error_dialogs>)
    swg_target_warnings(dxv_ss2_shaders_test)
    add_test(NAME dxv_ss2_shaders COMMAND dxv_ss2_shaders_test --source "${CMAKE_SOURCE_DIR}/src/client/graphics/Direct3d9")
    set_tests_properties(dxv_ss2_shaders PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
endif()
find_program(SWG_SS2_WINDOWS_POWERSHELL powershell.exe)
if(SWG_SS2_WINDOWS_POWERSHELL)
    add_test(NAME dxv_ss2_regen COMMAND "${SWG_SS2_WINDOWS_POWERSHELL}" -NoProfile -NonInteractive -ExecutionPolicy Bypass -File
                                        "${CMAKE_SOURCE_DIR}/scripts/build/Regen-SoftShadowShaders.ps1" -Check)
    set_tests_properties(dxv_ss2_regen PROPERTIES TIMEOUT 180 SKIP_RETURN_CODE 77)
endif()
