// CuiWidgetGroundRadarHost.cpp -- see CuiWidgetGroundRadarHost.h.  The defaults are the engine calls the original makes from CuiWidgetGroundRadar.
#include "UiScale.h"   // [ClientImprovements] uiScale (improvement)
#include "CuiWidgetGroundRadarHost.h"

#include "CuiLayerRenderer.h"
#include "Shader.h"
#include "StaticShader.h"
#include "Vector.h"
#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/VertexBufferFormat.h"
#include "clientGraphics/VertexBufferIterator.h"

#include <cstdio>

CuiWidgetGroundRadarHost::Services &CuiWidgetGroundRadarHost::services()
{
    static Services s_services;
    return s_services;
}

void CuiWidgetGroundRadarHost::reset()
{
    services() = Services();
}

// The real call needs ClientProceduralTerrainAppearance, whose library (swg_client_terrain_appearance) carries the real TerrainObject classes and
// must not be linked with the stand-in of src/client/game/core (see its CMakeLists).  The binding lives in CuiWidgetGroundRadarTerrainBinding.cpp (library
// swg_client_cui_widget_ground_radar_terrain); until it is installed this is UNIMPLEMENTED: no texture is made, exactly like the original without a terrain.
void CuiWidgetGroundRadarHost::generateRadarMap(ClientProceduralTerrainAppearance &, const Vector &, float, int, RadarMapResult &result, bool, const float[4], bool)
{
    static bool s_reported = false;
    if (!s_reported)
    {
        s_reported = true;
        std::fprintf(stderr, "UNIMPLEMENTED: CuiWidgetGroundRadar: ClientProceduralTerrainAppearance::generateRadarMap is not bound "
                             "(link swg_client_cui_widget_ground_radar_terrain and call CuiWidgetGroundRadarTerrainBinding::install())\n");
    }
    result = RadarMapResult();
}

void CuiWidgetGroundRadarHost::flushRenderQueue()
{
    CuiLayerRenderer::flush();
}

// the part after the setup: setStaticShader(shader->prepareToView), a local DynamicVertexBuffer of format 0x520b (position, transformed, colour 0
// two 2d texture coordinate sets) with the four corners, setVertexBuffer, drawTriangleFan
void CuiWidgetGroundRadarHost::drawRadarQuad(Shader &shader, const RadarQuad &quad)
{
    Graphics::setStaticShader(shader.prepareToView(), 0);
    VertexBufferFormat format;
    format.setFlags(VertexBufferFormat::F_position | VertexBufferFormat::F_transformed | VertexBufferFormat::F_color0 | VertexBufferFormat::F_textureCoordinateCount2 |
                    VertexBufferFormat::F_textureCoordinateSet0_2d | VertexBufferFormat::F_textureCoordinateSet1_2d);     // 0x520b
    DynamicVertexBuffer buffer(format);
    buffer.lock(4, false);
    VertexBufferWriteIterator v = buffer.begin();
    for (int i = 0; i < 4; ++i)
    {
        // improvement ([ClientImprovements] uiScale, UiScale.h): the quad is in interface pixels, drawn like the UI's own vertices (100 %: the v1.0 position)
        v.setPosition(UiScale::toPixels(quad.x[i]), UiScale::toPixels(quad.y[i]), 1.0f);
        v.setOoz(1.0f);
        v.setTextureCoordinates(0, quad.u0[i], quad.v0[i]);
        v.setTextureCoordinates(1, quad.u1[i], quad.v1[i]);
        v.setColor0(quad.color);
        ++v;
    }
    buffer.unlock();
    Graphics::setVertexBuffer(buffer);
    Graphics::drawTriangleFan();
}
