# recon_s207_r.dll -- our reconstruction of s207_r.dll (Direct3d9_vsps). Loaded via LoadLibrary + GetApi (the recovered Gl_api ABI,
# GraphicsApi.h). Library sources are split by the layers of the original flat translation unit (see Direct3d9Internal.h).
# The plugin links the sharedFoundation class it uses (MemoryBlockManager) statically from swg_shared_foundation_core. The original
# imports that code from the exe (DllExport) instead; the managers are plugin-owned objects either way, but here their code is a second
# copy and their storage (like the plugin's std containers) comes from the DLL's CRT heap rather than the exe's MemoryManager.
# D3DX (statically linked into the original) is NOT linked and no d3dx9_NN.dll is loaded: the two surface functions the plugin uses (D3DXLoadSurfaceFromSurface,
# D3DXSaveSurfaceToFileA) are reconstructed on plain Direct3D 9 in SurfaceConvert.cpp; the JPEG encoder of screenShot is the IJG libjpeg 6b of third_party/libjpeg-6b
# (ScreenShotJpeg.cpp), as in the original.  swg_d3d9_surface_copy is a static library so that other targets can link the same code.
# The Direct3D 9 shader assembler (replaces the D3DXAssembleShader of the original's statically linked D3DX for the "//asm" vertex programs; see
# ShaderAssembler.h).  A static library so that other targets (src/tools/hlslHelper) link the same code.
add_library(swg_shader_assembler STATIC ShaderAssembler.cpp)
target_include_directories(swg_shader_assembler PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
swg_target_warnings(swg_shader_assembler)

# improvement: the vs_2_0 rewriter of the GPU skinning variants (SkinningShaderRewriter.h).  A static library so that tests can link
# the same code.
add_library(swg_d3d9_skinning_rewriter STATIC SkinningShaderRewriter.cpp)
target_include_directories(swg_d3d9_skinning_rewriter PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_d3d9_skinning_rewriter PUBLIC swg_shader_assembler)
swg_target_warnings(swg_d3d9_skinning_rewriter)

# improvement: the shader cache -- SHA-256 keys, verified entry files, atomic writes, the size bound (ShaderCache.h).  A static library so
# that other targets (src/tools/hlslHelper) link the same code.
add_library(swg_d3d9_shader_cache STATIC ShaderCache.cpp)
target_include_directories(swg_d3d9_shader_cache PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
swg_target_warnings(swg_d3d9_shader_cache)
# improvement: the rule of the anisotropic stages (AnisotropicFiltering.h, [ClientImprovements] anisotropicFiltering).  A static
# library so tests/w33_07 checks the same code.
add_library(swg_d3d9_anisotropic_filtering STATIC AnisotropicFiltering.cpp)
target_include_directories(swg_d3d9_anisotropic_filtering PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
swg_target_warnings(swg_d3d9_anisotropic_filtering)

# improvement: the keys of every visual upgrade of the plugin, read in one place (Direct3d9SceneSettings.h: renderScale, msaa, smaa,
# shadowSoftness, hdr ...).  A static library so tests/dxvk_visuals/k1 reads the same code with a configuration of its own.
add_library(swg_d3d9_scene_settings STATIC Direct3d9SceneSettings.cpp
    Direct3d9TestSwitches.cpp)  # the one reader of the upgrades' test switches (none read with enabled=0)
target_include_directories(swg_d3d9_scene_settings PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
swg_target_warnings(swg_d3d9_scene_settings)

# improvement: the remembered window position of a per monitor DPI aware client (WindowPosition.h): the plugin's install / positionWindow
# read and clamp it; the exe's Graphics::windowPositionChanged saves it in the v1.0 (unaware) coordinates (src/client/graphics/core compiles the same file, so its
# standalone test build needs no target of this directory).  Win32 only; tests/w34_05.
add_library(swg_d3d9_window_position STATIC WindowPosition.cpp)
target_include_directories(swg_d3d9_window_position PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_d3d9_window_position PUBLIC user32 gdi32)
swg_target_warnings(swg_d3d9_window_position)

# improvement: the DXVK_CONFIG text that keeps DXVK from making a [ClientImprovements] dpiAware=0 client DPI aware (DxvkConfig.h).  A static library so
# tests/dxvkConfig checks the same code.
add_library(swg_d3d9_dxvk_config STATIC DxvkConfig.cpp)
target_include_directories(swg_d3d9_dxvk_config PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
swg_target_warnings(swg_d3d9_dxvk_config)

# improvement: the HDR output's display state, DXVK's extension interfaces and the route choice (HdrDisplay.h).  A static library so
# tests/dxvk_visuals/hdr checks the same code.  dxgi.dll is loaded at run time, not linked.
add_library(swg_d3d9_hdr STATIC HdrDisplay.cpp HdrConvert.cpp)   # HdrConvert.h: the convert pass's arithmetic, the CPU model of the tests
target_include_directories(swg_d3d9_hdr PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_d3d9_hdr PUBLIC d3d9 user32)
swg_target_warnings(swg_d3d9_hdr)

# improvement: SMAA 1x's generated tables (Direct3d9SmaaTables.h), the CPU reference of its three passes
# (Direct3d9SmaaReference.h) and the pass on a Direct3D 9 device (Direct3d9Smaa.h: device objects, states, capability checks, the self-check; the device
# comes in as a parameter, no plugin global).  The programs' bytecode is the checked-in header Direct3d9SmaaShaders.h, made from Direct3d9Smaa.hlsl by
# scripts/build/Regen-SmaaShaders.ps1.  Linked into the plugin (Direct3d9SmaaFrame.cpp runs it in the scene target's composite); tests/dxvk-visuals/smaa
# links it too.
add_library(swg_d3d9_smaa STATIC Direct3d9SmaaTables.cpp Direct3d9SmaaReference.cpp Direct3d9Smaa.cpp)
target_include_directories(swg_d3d9_smaa PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
swg_target_warnings(swg_d3d9_smaa)

# improvement: the soft passes of [ClientImprovements] shadowSoftness behind a small state interface
# (Direct3d9SoftShadowPasses.h), with the programs' bytecode as the checked-in header Direct3d9SoftShadowsShaders.h (made from Direct3d9SoftShadows.hlsl
# by scripts/build/Regen-SoftShadowShaders.ps1).  A static library so the tests can drive the same passes.
add_library(swg_d3d9_soft_shadows STATIC Direct3d9SoftShadowPasses.cpp)
target_include_directories(swg_d3d9_soft_shadows PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_d3d9_soft_shadows PUBLIC d3d9)
swg_target_warnings(swg_d3d9_soft_shadows)

add_library(swg_d3d9_surface_copy STATIC SurfaceConvert.cpp)
target_include_directories(swg_d3d9_surface_copy PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_d3d9_surface_copy PUBLIC d3d9 dxguid)
swg_target_warnings(swg_d3d9_surface_copy)

add_library(swg_d3d9_screenshot_jpeg STATIC ScreenShotJpeg.cpp)
target_include_directories(swg_d3d9_screenshot_jpeg PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_d3d9_screenshot_jpeg PUBLIC swg_libjpeg6b)
swg_target_warnings(swg_d3d9_screenshot_jpeg)

# test-only measurement: the census of a pixel program's output clamp (_sat) for the HDR measurement (HdrShaderCensus.h).  A static
# library so tests/dxvk_visuals/hdr3a checks the same code.
add_library(swg_d3d9_hdr_census STATIC HdrShaderCensus.cpp PixelSaturateRewriter.cpp)   # the highlights' saturated variants (PixelSaturateRewriter.h)
target_include_directories(swg_d3d9_hdr_census PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
swg_target_warnings(swg_d3d9_hdr_census)

add_library(recon_s207_r SHARED
    Direct3d9.cpp
    Direct3d9Support.cpp
    Direct3d9Device.cpp
    Direct3d9RenderState.cpp
    Direct3d9Draw.cpp
    Direct3d9Buffers.cpp
    Direct3d9Texture.cpp
    Direct3d9Shader.cpp
    Direct3d9Ex.cpp             # the Direct3D 9Ex device path, [ClientImprovements] d3d9Ex (Direct3d9Ex.h)
    Direct3d9Skinning.cpp       # improvement: Recon_GetSkinningApi, the GPU skinning extension
    Direct3d9LatencyProbe.cpp   # the frame latency probe (SWG_FRAME_LATENCY_PROBE, measurement only)
    Direct3d9ShaderBuild.cpp    # improvement: [ClientImprovements] shaderCache, the shader build measurement (Recon_GetShaderBuildStatistics)
    Direct3d9StateCache.cpp     # improvement: [ClientImprovements] fastRendering, the shader constant / declaration shadow; Recon_GetRenderStatistics
    Direct3d9Anisotropic.cpp    # improvement: anisotropic minification, [ClientImprovements] anisotropicFiltering
    Direct3d9Timing.cpp         # measurement only: the plugin's part timers of the breakdown, Recon_GetRenderTimings (RenderTimingApi.h)
    Direct3d9Hdr.cpp            # improvement: the HDR output -- request, display state, route, the scRGB swap chain, the convert
                                # pass, the highlights (Direct3d9Hdr.h; the bytecode is Direct3d9HdrShaders.h, made from Direct3d9Hdr.hlsl by
                                # scripts/build/Regen-HdrShaders.ps1)
    Direct3d9SoftShadows.cpp    # improvement: [ClientImprovements] shadowSoftness: the marker Recon_ShadowAlpha (ShadowAlphaApi.h), the
                                # INTZ scene depth, the soft passes over the plugin's caches, Recon_GetSoftShadowStatistics (SoftShadowStatisticsApi.h)
    Direct3d9SceneTarget.cpp    # improvement: [ClientImprovements] renderScale, the scene target (Direct3d9SceneTarget.h)
    Direct3d9HdrMeasure.cpp     # test-only: the HDR measurement over the float scene (Direct3d9HdrMeasure.h; test switches only)
    Direct3d9GpuTiming.cpp      # measurement only: SWG_DV_GPU_TIMING, the GPU timestamps of the frame and the upgrades' passes, Recon_DvGetGpuTiming
    Direct3d9SceneComposite.cpp    # improvement: renderScaleFilter, the composite's filter programs (Direct3d9SceneComposite.h; the
                                # bytecode is Direct3d9SceneCompositeShaders.h, made from Direct3d9SceneComposite.hlsl by scripts/build/Regen-SceneCompositeShaders.ps1)
    Direct3d9SmaaFrame.cpp)     # improvement: [ClientImprovements] smaa, the SMAA pass as the scene target's post pass, Recon_GetSmaaStatistics
target_include_directories(recon_s207_r PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../ClientGraphics)
target_link_libraries(recon_s207_r PRIVATE d3d9 ddraw dxguid swg_shared_foundation_core swg_shader_assembler swg_d3d9_surface_copy swg_d3d9_screenshot_jpeg
                      swg_d3d9_skinning_rewriter swg_d3d9_shader_cache swg_d3d9_anisotropic_filtering swg_d3d9_window_position swg_d3d9_scene_settings
                      swg_d3d9_hdr swg_d3d9_soft_shadows swg_d3d9_hdr_census swg_d3d9_smaa)
# the word of a [ClientImprovements] key (improvementWord, Direct3d9Support.cpp: renderer, renderScaleFilter, aa) is read from swgemu.cfg + the command
# line with the exe's ConfigFile class -- on every build, so renderer=d3d9 gets the visual upgrades too
target_link_libraries(recon_s207_r PRIVATE swg_shared_config shell32)
# An x64 process cannot load the original 32-bit s207_r.dll; its D3DXCompileShader runs in the 32-bit helper process (src/tools/hlslHelper)
target_link_libraries(recon_s207_r PRIVATE swg_hlsl_helper_client)
# [ClientImprovements] hlslInProcess: the same programs compiled in the client's process by a 64-bit dll of the system (docs/improvements.md)
target_link_libraries(recon_s207_r PRIVATE swg_hlsl_inprocess)
target_sources(recon_s207_r PRIVATE Direct3d9Factory.cpp)      # the plugin's one device factory (x86: the bare Direct3D calls, see Direct3d9Factory.h)
if(SWG_VULKAN)
    # [ClientImprovements] renderer=vulkan -- the factory's renderer hook (a Direct3D 9 object made by DXVK); the key's word is read with improvementWord
    # (Direct3d9Renderer.cpp says why)
    target_sources(recon_s207_r PRIVATE Direct3d9Renderer.cpp)
    target_link_libraries(recon_s207_r PRIVATE swg_d3d9_dxvk_config)
endif()
set_target_properties(recon_s207_r PROPERTIES PREFIX "")
target_link_options(recon_s207_r PRIVATE /DEBUG /MAP)
swg_target_warnings(recon_s207_r)
