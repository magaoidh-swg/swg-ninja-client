# recon_s207_r.dll -- our reconstruction of s207_r.dll (Direct3d9_vsps). Loaded via LoadLibrary + GetApi (the recovered Gl_api ABI,
# GraphicsApi.h). Library sources are split by the layers of the original flat translation unit (see Direct3d9Internal.h).
# The plugin links the sharedFoundation class it uses (MemoryBlockManager) statically from swg_shared_foundation_core. The original
# imports that code from the exe (DllExport) instead; the managers are plugin-owned objects either way, but here their code is a second
# copy and their storage (like the plugin's std containers) comes from the DLL's CRT heap rather than the exe's MemoryManager.
# D3DX (statically linked into the original) is NOT linked and no d3dx9_NN.dll is loaded: the two surface functions the plugin uses (D3DXLoadSurfaceFromSurface,
# D3DXSaveSurfaceToFileA) are reconstructed on plain Direct3D 9 in SurfaceConvert.cpp; the JPEG encoder of screenShot is the IJG libjpeg 6b of third_party/libjpeg-6b
# (ScreenShotJpeg.cpp), as in the original.  swg_d3d9_surface_copy is a static library so that tests can link the same code.
# The Direct3D 9 shader assembler (replaces the D3DXAssembleShader of the original's statically linked D3DX for the "//asm" vertex programs; see
# ShaderAssembler.h).  A static library so that tests can link the same code.
add_library(swg_shader_assembler STATIC ShaderAssembler.cpp)
target_include_directories(swg_shader_assembler PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
swg_target_warnings(swg_shader_assembler)

add_library(swg_d3d9_surface_copy STATIC SurfaceConvert.cpp)
target_include_directories(swg_d3d9_surface_copy PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_d3d9_surface_copy PUBLIC d3d9 dxguid)
swg_target_warnings(swg_d3d9_surface_copy)

add_library(swg_d3d9_screenshot_jpeg STATIC ScreenShotJpeg.cpp)
target_include_directories(swg_d3d9_screenshot_jpeg PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(swg_d3d9_screenshot_jpeg PUBLIC swg_libjpeg6b)
swg_target_warnings(swg_d3d9_screenshot_jpeg)

add_library(recon_s207_r SHARED
    Direct3d9.cpp
    Direct3d9Support.cpp
    Direct3d9Device.cpp
    Direct3d9RenderState.cpp
    Direct3d9Draw.cpp
    Direct3d9Buffers.cpp
    Direct3d9Texture.cpp
    Direct3d9Shader.cpp)
target_include_directories(recon_s207_r PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../ClientGraphics)
target_link_libraries(recon_s207_r PRIVATE d3d9 ddraw dxguid swg_shared_foundation_core swg_shader_assembler swg_d3d9_surface_copy swg_d3d9_screenshot_jpeg)
set_target_properties(recon_s207_r PROPERTIES PREFIX "")
target_link_options(recon_s207_r PRIVATE /DEBUG /MAP)
swg_target_warnings(recon_s207_r)
