// CuiWidgetGroundRadarHost.h -- the seams between CuiWidgetGroundRadar and the engine classes it draws and generates the radar texture with.
#ifndef SWG_CLIENT_CUIWIDGETS_GROUNDRADAR_CUIWIDGETGROUNDRADARHOST_H
#define SWG_CLIENT_CUIWIDGETS_GROUNDRADARHOST_H

#include <functional>

class ClientProceduralTerrainAppearance;
class Shader;
class Vector;

namespace CuiWidgetGroundRadarHost
{
    // The square the terrain renderer produced (ClientProceduralTerrainAppearance::RadarMapResult): the shader (one more user, owned by the caller) and the
    // lower left corner of the square in world x / y / z.
    struct RadarMapResult
    {
        RadarMapResult() : shader(nullptr), x(0.0f), y(0.0f), z(0.0f) {}
        Shader *shader;
        float x, y, z;
    };

    // The four corners of the radar quad as the widget writes them into the vertex buffer (format 0x520b: position, transformed, colour 0, two 2d texture
    // coordinate sets): screen position, set 0 (the terrain texture of the radar shader) and set 1 (the whole-texture mask), vertex colour white.
    struct RadarQuad
    {
        float x[4], y[4];            // screen position (pixels), z and ooz are 1.0
        float u0[4], v0[4];          // texture coordinate set 0
        float u1[4], v1[4];          // texture coordinate set 1
        unsigned int color;          // PackedArgb::solidWhite
    };

    struct Services
    {
        // ClientProceduralTerrainAppearance::generateRadarMap: `radar` selects the circular radar texture, `color` is {a, r, g, b} in 0 .. 1.  The default
        // calls the appearance.
        std::function<void(ClientProceduralTerrainAppearance &appearance, const Vector &center, float radius, int size, RadarMapResult &result, bool radar,
                           const float color[4], bool drawCells)> generateRadarMap;
        // CuiLayerRenderer::flush: the pending UI quads go out before the widget draws with its own vertex buffer.  The default flushes the renderer.
        std::function<void()> flushRenderQueue;
        // setStaticShader(shader->prepareToView), a DynamicVertexBuffer of format 0x520b, drawTriangleFan.  The
        // default draws through Graphics.
        std::function<void(Shader &shader, const RadarQuad &quad)> drawRadarQuad;
    };

    Services &services();       // process-wide
    void reset();               // all hooks back to the defaults

    // The real calls an unset hook stands for (also callable from a hook that wants to forward).
    void generateRadarMap(ClientProceduralTerrainAppearance &appearance, const Vector &center, float radius, int size, RadarMapResult &result, bool radar,
                          const float color[4], bool drawCells);
    void flushRenderQueue();
    void drawRadarQuad(Shader &shader, const RadarQuad &quad);
}

#endif
