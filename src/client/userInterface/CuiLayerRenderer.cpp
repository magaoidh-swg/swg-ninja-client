// CuiLayerRenderer.cpp -- see CuiLayerRenderer.h.
#include "CuiLayerRenderer.h"

#include "UICanvas.h"
#include "UIManager.h"
#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/VertexBufferFormat.h"
#include "clientGraphics/VertexBufferIterator.h"
#include "Shader.h"
#include "StaticShader.h"
#include "UiScale.h"

#include <cstdio>
#include <cstdlib>
#include <memory>

namespace
{
    // capacity, vertices written, current shader, batch kind, the vertex buffer
    DynamicVertexBuffer *s_buffer = nullptr;
    int s_capacity = 0;
    int s_count = 0;
    Shader *s_shader = nullptr;
    int s_kind = 0;
    std::unique_ptr<VertexBufferWriteIterator> s_it;
    unsigned long s_quads = 0, s_draws = 0;

    const int kQuadKind = 1;                                  // flush also knows 5 (triangles)
    const int kLineKind = 3;
    const int kTriangleKind = 5;
    const int kLineBatchLimit = 500;                          // a line batch is flushed once more than 500 vertices are written
    const int kCornerOrder[4] = { 0, 1, 3, 2 };
    const float kTexelCenter = -0.5f;
    const float kUnitDepth = 1.0f;                            // used for both z and ooz

    VertexBufferFormat makeFormat()                           // flags 0x110b
    {
        VertexBufferFormat format;
        format.setPosition();
        format.setTransformed();
        format.setColor0();
        format.setNumberOfTextureCoordinateSets(1);
        format.setTextureCoordinateSetDimension(0, 2);
        return format;
    }

    uint32_t packArgb(const float a[4])                       // __ftol of c * 255.0f, a first
    {
        const uint32_t c0 = static_cast<uint32_t>(static_cast<int>(a[0] * 255.0f)) & 0xffu;
        const uint32_t c1 = static_cast<uint32_t>(static_cast<int>(a[1] * 255.0f)) & 0xffu;
        const uint32_t c2 = static_cast<uint32_t>(static_cast<int>(a[2] * 255.0f)) & 0xffu;
        const uint32_t c3 = static_cast<uint32_t>(static_cast<int>(a[3] * 255.0f)) & 0xffu;
        return (((c0 << 8 | c1) << 8) | c2) << 8 | c3;
    }

    void beginBatch()
    {
        int lockable = s_buffer->getNumberOfLockableDynamicVertices(false);
        if (lockable < 128)
            lockable = s_buffer->getNumberOfLockableDynamicVertices(true);
        s_capacity = lockable;                                // the whole lockable count (a quad never straddles: addQuad flushes first)
        s_buffer->lock(s_capacity, false);
        s_it.reset(new VertexBufferWriteIterator(s_buffer->begin()));
    }

    void useShader(Shader *shader)                             // the reference swap shared by both quad writers
    {
        if (shader == s_shader)
            return;
        if (shader)
            shader->fetch();
        if (s_shader)
            s_shader->release();
        s_shader = shader;
    }

    void prepare(Shader *shader)
    {
        if (s_kind != kQuadKind || (s_shader && shader != s_shader) || s_capacity < s_count + 4)
            CuiLayerRenderer::flush();
        if (s_count == 0)
            beginBatch();
        s_kind = kQuadKind;
        useShader(shader);
    }

    void writeVertex(float x, float y, float u, float v, uint32_t color)
    {
        VertexBufferWriteIterator &it = *s_it;
        // improvement ([ClientImprovements] uiScale, UiScale.h): the UI's interface pixels become window pixels here, the texel centre stays in window pixels;
        // at 100 % (the default) the position is the v1.0 one
        if (UiScale::isActive())
        {
            x = UiScale::toPixels(x);
            y = UiScale::toPixels(y);
        }
        it.setPosition(x + kTexelCenter, y + kTexelCenter, kUnitDepth);
        it.setOoz(kUnitDepth);
        it.setColor0(color);
        it.setTextureCoordinates(0, u, v);
        ++it;
        ++s_count;
    }
}

void CuiLayerRenderer::install()
{
    s_shader = nullptr;
    s_kind = 1;
    s_count = 0;
    s_buffer = new DynamicVertexBuffer(makeFormat());
}

void CuiLayerRenderer::remove()
{
    s_it.reset();
    if (s_shader)
    {
        s_shader->release();
        s_shader = nullptr;
    }
    delete s_buffer;
    s_buffer = nullptr;
    s_count = 0;
}

bool CuiLayerRenderer::isInstalled()
{
    return s_buffer != nullptr;
}

void CuiLayerRenderer::addQuad(Shader *shader, const UIFloatPoint vertices[4], const UIFloatPoint uvs[4], const float argb[4])
{
    if (!s_buffer)
        return;
    prepare(shader);
    ++s_quads;
    const uint32_t color = packArgb(argb);
    static const bool trace = std::getenv("UI_CUI_TRACE") != nullptr;
    if (trace && s_quads < 12)
        std::fprintf(stderr, "quad %lu shader %s color %08x v0 %g,%g v2 %g,%g uv0 %g,%g\n", s_quads, shader->getName(), color, vertices[0].x, vertices[0].y, vertices[2].x, vertices[2].y, uvs[0].x, uvs[0].y);
    for (int i = 0; i < 4; ++i)
    {
        const int k = kCornerOrder[i];
        writeVertex(vertices[k].x, vertices[k].y, uvs[k].x, uvs[k].y, color);
    }
}

void CuiLayerRenderer::addQuad(Shader *shader, const UIFloatPoint vertices[4], const UIFloatPoint uvs[4], const UIColor colors[4])
{
    if (!s_buffer)
        return;
    prepare(shader);
    ++s_quads;
    for (int i = 0; i < 4; ++i)
    {
        const int k = kCornerOrder[i];
        const uint32_t color = (static_cast<uint32_t>(colors[k].a) << 24) | (static_cast<uint32_t>(colors[k].r) << 16) | (static_cast<uint32_t>(colors[k].g) << 8) | colors[k].b;
        writeVertex(vertices[k].x, vertices[k].y, uvs[k].x, uvs[k].y, color);
    }
}

// two vertices per line, the colour of the batch call, z and ooz 1, the -0.5 texel-centre offset on top of the caller's
void CuiLayerRenderer::addLines(Shader *shader, int count, const UILine *lines, const UILine *uvs, const float argb[4])
{
    if (!s_buffer || count <= 0)
        return;
    if (s_kind != kLineKind || (s_shader && shader != s_shader) || kLineBatchLimit < s_count || s_capacity < s_count + 2 * count)
        flush();
    if (s_count == 0)
        beginBatch();
    s_kind = kLineKind;
    useShader(shader);
    const uint32_t color = packArgb(argb);
    for (int i = 0; i < count; ++i)
    {
        writeVertex(lines[i].p1.x, lines[i].p1.y, uvs[i].p1.x, uvs[i].p1.y, color);
        writeVertex(lines[i].p2.x, lines[i].p2.y, uvs[i].p2.x, uvs[i].p2.y, color);
    }
}

// three vertices per triangle (triangle list), one colour, the -0.5 texel-centre offset; flushed after 500 vertices
void CuiLayerRenderer::addTriangles(Shader *shader, int count, const UITriangle *triangles, const UITriangle *uvs, const float argb[4])
{
    if (!s_buffer || count <= 0)
        return;
    if (s_kind != kTriangleKind || (s_shader && shader != s_shader) || kLineBatchLimit < s_count || s_capacity < s_count + 3 * count)
        flush();
    if (s_count == 0)
        beginBatch();
    s_kind = kTriangleKind;
    useShader(shader);
    const uint32_t color = packArgb(argb);
    for (int i = 0; i < count; ++i)
    {
        writeVertex(triangles[i].p1.x, triangles[i].p1.y, uvs[i].p1.x, uvs[i].p1.y, color);
        writeVertex(triangles[i].p2.x, triangles[i].p2.y, uvs[i].p2.x, uvs[i].p2.y, color);
        writeVertex(triangles[i].p3.x, triangles[i].p3.y, uvs[i].p3.x, uvs[i].p3.y, color);
    }
}

unsigned int CuiLayerRenderer::packVertexColor(const float argb[4])
{
    const uint32_t a = static_cast<uint32_t>(static_cast<int>(argb[0] * 255.0f));
    const uint32_t r = static_cast<uint32_t>(static_cast<int>(argb[1] * 255.0f));
    const uint32_t g = static_cast<uint32_t>(static_cast<int>(argb[2] * 255.0f));
    const uint32_t b = static_cast<uint32_t>(static_cast<int>(argb[3] * 255.0f));
    return (((a << 8 | r) << 8) | g) << 8 | b;
}

// as addLines, but every vertex carries its own colour: the four floats (alpha, red, green, blue) of the vertex, each times 255 and truncated
// are packed WITHOUT masking (the plain colour is the same arithmetic)
void CuiLayerRenderer::addColoredLines(Shader *shader, int count, const UILine *lines, const UILine *uvs, const float *vertexArgb)
{
    if (!s_buffer || count <= 0)
        return;
    if (s_kind != kLineKind || (s_shader && shader != s_shader) || kLineBatchLimit < s_count || s_capacity < s_count + 2 * count)
        flush();
    if (s_count == 0)
        beginBatch();
    s_kind = kLineKind;
    useShader(shader);
    for (int i = 0; i < count; ++i)
    {
        for (int end = 0; end < 2; ++end)
        {
            const uint32_t color = packVertexColor(vertexArgb + 4 * (2 * i + end));
            const UIFloatPoint &p = end == 0 ? lines[i].p1 : lines[i].p2;
            const UIFloatPoint &uv = end == 0 ? uvs[i].p1 : uvs[i].p2;
            writeVertex(p.x, p.y, uv.x, uv.y, color);
        }
    }
}

void CuiLayerRenderer::flush()                                // draws the batch: quads, lines or triangles
{
    if (!s_shader || s_count == 0)
        return;
    if (s_kind != kQuadKind && s_kind != kLineKind && s_kind != kTriangleKind)
    {
        s_count = 0;
        return;
    }
    s_it.reset();
    s_buffer->unlock(s_count);
    Graphics::setStaticShader(s_shader->prepareToView(), 0);
    Graphics::setVertexBuffer(*s_buffer);
    if (s_kind == kLineKind)
        Graphics::drawLineList();
    else if (s_kind == kTriangleKind)
        Graphics::drawTriangleList();
    else
        Graphics::drawQuadList();
    ++s_draws;
    s_count = 0;
}

void CuiLayerRenderer::releaseShader(Shader *shader)
{
    if (s_shader == shader)
        flush();
}

unsigned long CuiLayerRenderer::quadCount()
{
    return s_quads;
}

unsigned long CuiLayerRenderer::drawCallCount()
{
    return s_draws;
}
