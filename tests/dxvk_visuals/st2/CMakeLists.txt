# The scene target's composite programs -- their bytecode, checked in as src/client/graphics/Direct3d9/Direct3d9SceneCompositeShaders.h (made from
# Direct3d9SceneComposite.hlsl by scripts/build/Regen-SceneCompositeShaders.ps1), against the source.  No GPU.  ctest -R ^dxv_st2_
#   dxv_st2_shaders   the header not stale against its source; the table of programs covers every (filter, taps) the composite can ask for; versions,
#                     end tokens, the constant registers (c32 / c33 only); the same source compiled through the plugin's in-process D3DCompiler_47;
#                     instruction slots below 512.  SKIP 77 without D3DCompiler_47.dll
#   dxv_st2_regen     scripts/build/Regen-SceneCompositeShaders.ps1 -Check: the header is byte for byte what the SDK's fxc makes of the source.  SKIP 77
#                     without fxc, or with another SDK's
if(TARGET swg_hlsl_inprocess AND TARGET swg_d3d9_shader_cache)
    add_executable(dxv_st2_shaders_test dxv_st2_shaders_test.cpp)
    target_link_libraries(dxv_st2_shaders_test PRIVATE swg_hlsl_inprocess swg_d3d9_shader_cache)
    target_sources(dxv_st2_shaders_test PRIVATE $<TARGET_OBJECTS:swg_test_no_error_dialogs>)
    swg_target_warnings(dxv_st2_shaders_test)
    add_test(NAME dxv_st2_shaders COMMAND dxv_st2_shaders_test --source "${CMAKE_SOURCE_DIR}/src/client/graphics/Direct3d9")
    set_tests_properties(dxv_st2_shaders PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
endif()

find_program(SWG_ST2_WINDOWS_POWERSHELL powershell.exe)
if(SWG_ST2_WINDOWS_POWERSHELL)
    add_test(NAME dxv_st2_regen COMMAND "${SWG_ST2_WINDOWS_POWERSHELL}" -NoProfile -NonInteractive -ExecutionPolicy Bypass -File
                                        "${CMAKE_SOURCE_DIR}/scripts/build/Regen-SceneCompositeShaders.ps1" -Check)
    set_tests_properties(dxv_st2_regen PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
endif()
