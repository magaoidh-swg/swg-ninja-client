// w16_03_cui_test -- the engine canvas of the UI <-> engine bridge (CuiLayer::EngineCanvas) without a graphics device: the per-vertex colour line entry
// that UIEllipse's line mode draws through no longer reports itself as unimplemented and tolerates a missing device like its siblings (quads, triangles); the vertex
// colour packing of the line batch is the float arithmetic of the original.
#include "TestHarness.h"

#include "CuiLayer.h"
#include "CuiLayerRenderer.h"
#include "UIManager.h"

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    CHECK(!CuiLayerRenderer::isInstalled());
    CuiLayer::EngineCanvas *canvas = new CuiLayer::EngineCanvas;
    canvas->Attach(nullptr);

    const size_t before = UIManager::unimplementedReports().size();
    const UILine lines[2] = { UILine(UIFloatPoint(1, 2), UIFloatPoint(3, 4)), UILine(UIFloatPoint(5, 6), UIFloatPoint(7, 8)) };
    const UIFloatPoint uvs[4] = { UIFloatPoint(0, 0), UIFloatPoint(1, 0), UIFloatPoint(0, 1), UIFloatPoint(1, 1) };
    const UIColor colors[4] = { UIColor(255, 0, 0, 255), UIColor(0, 255, 0, 128), UIColor(0, 0, 255, 0), UIColor(1, 2, 3, 4) };
    // no device (the renderer is not installed, no shader preloaded): the call returns quietly, with and without texture coordinates / colours
    canvas->RenderLines(nullptr, 2, lines, uvs, colors);
    canvas->RenderLines(nullptr, 1, lines, nullptr, nullptr);
    canvas->RenderLines(nullptr, 0, lines, uvs, colors);
    CHECK_EQ(UIManager::unimplementedReports().size(), before);

    // the vertex colour of the line batch: each of the four floats (alpha, red, green, blue) times 255, truncated, packed without masking
    const float argb[4] = { 128 * (1.0f / 255.0f), 255 * (1.0f / 255.0f), 1 * (1.0f / 255.0f), 0.0f };
    CHECK_EQ(CuiLayerRenderer::packVertexColor(argb), 0x80ff0100u);
    const float over[4] = { 1.5f, 0.0f, 0.0f, 0.0f };   // out of range values are not clamped: 382 << 24 wraps the high byte, the original does the same
    CHECK_EQ(CuiLayerRenderer::packVertexColor(over), (382u << 24));
    canvas->Detach(nullptr);
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
