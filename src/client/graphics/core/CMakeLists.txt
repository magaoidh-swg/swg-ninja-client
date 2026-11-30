# clientGraphics core: the exe-side Graphics front end over Gl_api, ConfigClientGraphics, GraphicsOptionTags, Texture/TextureList/
# TextureFormatInfo, the vertex / index buffer families and their iterators.
#
# Integrate from src/client/CMakeLists.txt (after the shared libraries) with:
#     add_subdirectory(graphics/core)
#
# Linked into SwgClient (which exports the plugin-visible members, SwgClient/EngineExports.cpp); the skeleton `namespace Graphics` of
# src/client/graphics/ClientGraphics was retired at integration.  Standalone use: tests/clientGraphics.
cmake_minimum_required(VERSION 3.16)

foreach(dep swg_shared_foundation swg_shared_file swg_shared_config swg_shared_debug swg_shared_foundation_core swg_shared_math swg_shared_localization swg_shared_asynchronous_loader)
    if(NOT TARGET ${dep})
        message(FATAL_ERROR "src/client/graphics/core needs ${dep}: add_subdirectory(src/shared), src/shared/foundation and src/shared/math first")
    endif()
endforeach()

add_library(swg_client_graphics_core STATIC
    clientGraphics/GraphicsHost.cpp
    clientGraphics/ConfigClientGraphics.cpp
    clientGraphics/GraphicsOptionTags.cpp
    clientGraphics/TextureFormatInfo.cpp
    clientGraphics/Texture.cpp
    clientGraphics/TextureList.cpp
    clientGraphics/VertexBuffer.cpp
    clientGraphics/HardwareVertexBuffer.cpp
    clientGraphics/StaticVertexBuffer.cpp
    clientGraphics/DynamicVertexBuffer.cpp
    clientGraphics/SystemVertexBuffer.cpp
    clientGraphics/VertexBufferVector.cpp
    clientGraphics/IndexBuffers.cpp
    clientGraphics/Graphics.cpp
    clientGraphics/GraphicsDebugDraw.cpp
    clientGraphics/RenderCpuStatistics.cpp      # the frame statistics of SWG_W33_01_STATS
    clientGraphics/BatchShadowStatistics.cpp    # the batch renderer / shadow volume statistics of SWG_W34_03_STATS
    clientGraphics/FastAppearances.cpp)         # [ClientImprovements] fastAppearances, the graphics side
# include root = this directory ("clientGraphics/Graphics.h"); GraphicsApi.h lives in the plugin ABI directory (read-only here)
target_include_directories(swg_client_graphics_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../ClientGraphics)
# StaticShader.h (client-graphics-shaders) is used header-only: Graphics::setStaticShader calls the inline StaticShader::isValid
target_include_directories(swg_client_graphics_core PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../shader)
target_link_libraries(swg_client_graphics_core PUBLIC swg_shared_localization swg_shared_foundation_core swg_shared_math swg_shared_file swg_shared_config swg_shared_debug user32)
# TextureList::assignAsynchronousLoaderFunctions binds "dds" in the loader (src/shared/sharedFile/asynchronousLoader)
target_link_libraries(swg_client_graphics_core PRIVATE swg_shared_asynchronous_loader)
# Graphics::drawExtent draws the sharedCollision Extent / BoxExtent classes (the standalone tests/clientGraphics build has no collision library: it keeps the UNIMPLEMENTED log)
if(TARGET swg_shared_collision)
    target_link_libraries(swg_client_graphics_core PRIVATE swg_shared_collision)
    target_compile_definitions(swg_client_graphics_core PRIVATE SWG_GRAPHICS_HAS_COLLISION=1)
endif()
# Graphics::windowPositionChanged saves the position of a per monitor DPI aware window in the v1.0 (unaware) coordinates
# (src/client/graphics/Direct3d9/WindowPosition.h; the plugin links the same file as swg_d3d9_window_position)
target_sources(swg_client_graphics_core PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../Direct3d9/WindowPosition.cpp)
target_compile_features(swg_client_graphics_core PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(swg_client_graphics_core PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS /utf-8)
endif()
