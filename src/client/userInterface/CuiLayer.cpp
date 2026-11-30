// CuiLayer.cpp -- see CuiLayer.h.
#include "CuiLayer.h"

#include "CuiLayerRenderer.h"
#include "LocalizationManager.h"
#include "Shader.h"
#include "ShaderTemplateList.h"
#include "StaticShader.h"
#include "StringId.h"
#include "Tag.h"
#include "clientGraphics/Graphics.h"
#include "Os.h"
#include "UICursor.h"
#include "UIImageFragment.h"
#include "UIImageFrame.h"
#include "UIImageStyle.h"
#include "clientGraphics/Texture.h"
#include "clientGraphics/TextureList.h"

#include <cstdio>
#include <vector>

namespace
{
    float s_useStampTime = 0.0f;
    int s_useStampFrame = 0;
    bool s_canvasLogging = false;                               // debug flag ClientUserInterface/canvases

    const Tag TAG_MAIN = 0x4d41494e;                            // 'MAIN', the texture tag the UI shaders sample

    UIString widen(const std::string &s)
    {
        UIString out;
        out.reserve(s.size());
        for (size_t i = 0; i < s.size(); ++i)
            out.push_back(static_cast<UIChar>(static_cast<unsigned char>(s[i])));
        return out;
    }

    std::string narrow(const UIString &s)
    {
        std::string out;
        out.reserve(s.size());
        for (size_t i = 0; i < s.size(); ++i)
            out.push_back(static_cast<char>(s[i] & 0xff));
        return out;
    }

    void warn(const char *format, const char *a, const char *b)
    {
        std::fprintf(stderr, "WARNING: ");
        std::fprintf(stderr, format, a, b);
        std::fprintf(stderr, "\n");
    }
}

// ------------------------------------------------------------------------------------------------------------------------ install / remove

void CuiLayer::install()
{
    CuiLayerRenderer::install();
}

void CuiLayer::remove()
{
    CuiLayerRenderer::remove();
}

// ------------------------------------------------------------------------------------------------------------------------ TextureCanvas

namespace
{
    // improvement (smoothPlay): the held read-ahead of the marked canvases' texture files (TextureCanvas::SetReadAheadFunctions); null: off, the original path
    CuiLayer::TextureCanvas::ReadAheadFunction s_readAheadFunction = nullptr;
    CuiLayer::TextureCanvas::DropReadAheadFunction s_dropReadAheadFunction = nullptr;
}

void CuiLayer::TextureCanvas::SetReadAheadFunctions(ReadAheadFunction readAhead, DropReadAheadFunction drop)
{
    s_readAheadFunction = readAhead;
    s_dropReadAheadFunction = drop;
}

bool CuiLayer::TextureCanvas::IsReadAheadOn() { return s_readAheadFunction != nullptr; }

void CuiLayer::TextureCanvas::SetReadAhead(bool enabled)
{
    if (mReadAhead == enabled || mTextureName.empty())
        return;
    mReadAhead = enabled;
    if (enabled)
    {
        if (!mLoaded && s_readAheadFunction)
            s_readAheadFunction(mTextureName.c_str());
    }
    else if (s_dropReadAheadFunction)
        s_dropReadAheadFunction(mTextureName.c_str());
}

CuiLayer::TextureCanvas::TextureCanvas(const std::string &shaderName, const std::string &textureName)
    : UICanvas(UISize(0, 0)), mShaderName(shaderName), mTextureName(textureName), mShader(nullptr), mLoaded(false), mStampTime(0.0f), mStampFrame(0), mReadAhead(false)
{
    // a non-empty name gets the standard directory and extension: "x" -> "shader/x.sht" and "texture/x.dds"
    if (!mShaderName.empty())
        mShaderName = "shader/" + mShaderName + ".sht";
    if (!mTextureName.empty())
        mTextureName = "texture/" + mTextureName + ".dds";
}

CuiLayer::TextureCanvas::~TextureCanvas()
{
    // improvement (smoothPlay): the held read-ahead of a marked canvas goes with it
    if (mReadAhead && s_dropReadAheadFunction && !mTextureName.empty())
        s_dropReadAheadFunction(mTextureName.c_str());
    if (mShader)
    {
        CuiLayerRenderer::releaseShader(mShader);
        mShader->release();
        mShader = nullptr;
    }
}

UIBaseObject *CuiLayer::TextureCanvas::Clone() const
{
    return nullptr;
}

Shader *CuiLayer::TextureCanvas::loadShader(UISize &size)
{
    Shader *result = nullptr;
    const Texture *texture = nullptr;
    const char *shaderFile = mShaderName.empty() ? "shader/uicanvas_filtered.sht" : mShaderName.c_str();
    const ShaderTemplate *shaderTemplate = ShaderTemplateList::fetch(shaderFile);
    if (!shaderTemplate)
    {
        warn("No such UI shader template: '%s'%s", shaderFile, "");
    }
    else
    {
        Shader *shader = shaderTemplate->fetchModifiableShader();
        StaticShader *staticShader = shader ? shader->getStaticShader() : nullptr;
        if (mTextureName.empty())
        {
            result = shader;
            if (staticShader)
            {
                if (staticShader->getTexture(TAG_MAIN, texture) && texture)
                    texture->fetch();
                else
                    texture = nullptr;
            }
        }
        else
        {
            texture = TextureList::fetch(mTextureName.c_str());
            if (!texture)
            {
                warn("No such UI texture: '%s'%s", mTextureName.c_str(), "");
                if (shader)
                    shader->release();
            }
            else if (staticShader)
            {
                staticShader->setTexture(TAG_MAIN, *texture);
                result = shader;
            }
        }
        shaderTemplate->release();
    }
    if (!texture)
    {
        warn("UI shader with no texture: '%s' '%s'", mTextureName.c_str(), shaderFile);
    }
    else
    {
        size.x = texture->getWidth();
        size.y = texture->getHeight();
        texture->release();
    }
    return result;
}

void CuiLayer::TextureCanvas::Load()
{
    if (mShader)
    {
        CuiLayerRenderer::releaseShader(mShader);
        mShader->release();
        mShader = nullptr;
    }
    UISize size(0, 0);
    mShader = loadShader(size);
    if (mShader)
        SetSize(size);
    mLoaded = true;
    if (s_canvasLogging)
        std::fprintf(stderr, "-- Cui initialized shader [%s][%s]\n", mShaderName.c_str(), mTextureName.c_str());
}

void CuiLayer::TextureCanvas::Unload()
{
    if (mShader)
    {
        CuiLayerRenderer::releaseShader(mShader);
        mShader->release();
        mShader = nullptr;
    }
    mLoaded = false;
    if (s_canvasLogging)
        std::fprintf(stderr, "-- Cui unloaded shader [%s][%s]\n", mShaderName.c_str(), mTextureName.c_str());
    // improvement (smoothPlay; no function set = the original path): a marked canvas's file is read ahead again for its next first draw
    if (mReadAhead && s_readAheadFunction && !mTextureName.empty())
        s_readAheadFunction(mTextureName.c_str());
}

Shader *CuiLayer::TextureCanvas::GetShader()
{
    if (!mLoaded)
        Load();
    mStampTime = s_useStampTime;
    mStampFrame = s_useStampFrame;
    return mShader;
}

void CuiLayer::TextureCanvas::GetSize(UISize &out) const
{
    if (!mLoaded)
        const_cast<TextureCanvas *>(this)->Load();
    UICanvas::GetSize(out);
}

long CuiLayer::TextureCanvas::GetWidth() const
{
    if (!mLoaded)
        const_cast<TextureCanvas *>(this)->Load();
    return UICanvas::GetWidth();
}

long CuiLayer::TextureCanvas::GetHeight() const
{
    if (!mLoaded)
        const_cast<TextureCanvas *>(this)->Load();
    return UICanvas::GetHeight();
}

void CuiLayer::TextureCanvas::Reload(const UINarrowString &newTextureName)
{
    if (newTextureName == mTextureName)
        return;
    // improvement (smoothPlay): a marked canvas forgets the held bytes of its old file (the new one is loaded right away)
    if (mReadAhead && s_dropReadAheadFunction && !mTextureName.empty())
        s_dropReadAheadFunction(mTextureName.c_str());
    mTextureName = newTextureName;
    Load();
}

void CuiLayer::TextureCanvas::SetUseStamp(float time, int frame)
{
    s_useStampTime = time;
    s_useStampFrame = frame;
}

void CuiLayer::TextureCanvas::SetLogging(bool enabled)
{
    s_canvasLogging = enabled;
}

// ------------------------------------------------------------------------------------------------------------------------ EngineCanvas

namespace
{
    // ShaderTemplateList::get2dVertexColorAStaticShader: what the engine canvas draws with when the source canvas has no shader
    Shader *untexturedShader()
    {
        return const_cast<StaticShader *>(ShaderTemplateList::find2dVertexColorAStaticShader());
    }
}

CuiLayer::EngineCanvas::EngineCanvas() : UICanvas(UISize(0, 0))
{
}

void CuiLayer::EngineCanvas::RenderQuad(const UICanvas *src, const UIFloatPoint vertices[4], const UIFloatPoint uvs[4])
{
    // the current colour as floats: byte / 255, alpha first
    const UIColor &c = GetCurrentState().Color;
    const float scale = 1.0f / 255.0f;
    const float argb[4] = { c.a * scale, c.r * scale, c.g * scale, c.b * scale };

    TextureCanvas *texture = const_cast<TextureCanvas *>(static_cast<const TextureCanvas *>(src));
    Shader *shader = texture ? texture->GetShader() : nullptr;
    if (!shader)
        shader = untexturedShader();                            // a solid fill (no canvas: the caret, selection, backgrounds) uses 2d_vertexcolora
    if (!shader)
        return;                                                 // only before the vertex colour shaders are preloaded (headless)

    UIFloatPoint deformed[4];
    const UIFloatPoint *points = vertices;
    if (IsDeforming())
    {
        Deform(vertices, deformed, 4);
        points = deformed;
    }
    CuiLayerRenderer::addQuad(shader, points, uvs, argb);
}

void CuiLayer::EngineCanvas::RenderQuad(const UICanvas *src, const UIFloatPoint vertices[4], const UIFloatPoint uvs[4], const UIColor colors[4])
{
    TextureCanvas *texture = const_cast<TextureCanvas *>(static_cast<const TextureCanvas *>(src));
    Shader *shader = texture ? texture->GetShader() : nullptr;
    if (!shader)
        shader = untexturedShader();
    if (!shader)
        return;
    UIFloatPoint deformed[4];
    const UIFloatPoint *points = vertices;
    if (IsDeforming())
    {
        Deform(vertices, deformed, 4);
        points = deformed;
    }
    CuiLayerRenderer::addQuad(shader, points, uvs, colors);
}

// slot 39: the lines with a colour per vertex (two per line).  The caller (UIEllipse's line mode) has transformed the points itself, so there is no
// translation and no clipping here; `uvs` is read as numLines UILines (a null pointer gives zero texture coordinates) and the byte colours become four
// floats (byte / 255, alpha first).  One batch call.  Without colours the original fills in white for only
// numLines of the 2 * numLines vertices; here every vertex gets it.
void CuiLayer::EngineCanvas::RenderLines(const UICanvas *src, int numLines, const UILine *lines, const UIFloatPoint *uvs, const UIColor *colors)
{
    TextureCanvas *texture = const_cast<TextureCanvas *>(static_cast<const TextureCanvas *>(src));
    Shader *shader = texture ? texture->GetShader() : nullptr;
    if (!shader)
    {
        shader = untexturedShader();                            // no texture: the untextured shader, and the pending batch is flushed
        CuiLayerRenderer::flush();
    }
    if (!shader || numLines <= 0)
        return;

    static std::vector<UILine> s_lines;
    static std::vector<UILine> s_uvs;
    static std::vector<float> s_argb;                           // four floats per vertex
    s_lines.assign(lines, lines + numLines);
    if (uvs)
        s_uvs.assign(reinterpret_cast<const UILine *>(uvs), reinterpret_cast<const UILine *>(uvs) + numLines);
    else
        s_uvs.assign(static_cast<size_t>(numLines), UILine(UIFloatPoint(0.0f, 0.0f), UIFloatPoint(0.0f, 0.0f)));
    const float scale = 1.0f / 255.0f;
    s_argb.clear();
    for (int i = 0; i < 2 * numLines; ++i)
    {
        const UIColor c = colors ? colors[i] : UIColor(255, 255, 255, 255);
        s_argb.push_back(c.a * scale);
        s_argb.push_back(c.r * scale);
        s_argb.push_back(c.g * scale);
        s_argb.push_back(c.b * scale);
    }
    CuiLayerRenderer::addColoredLines(shader, numLines, &s_lines[0], &s_uvs[0], &s_argb[0]);
}

namespace
{
    // Cohen-Sutherland against the canvas clipping rectangle (its ints compared as floats).  Outcodes: 1 above top, 2 below bottom
    // 4 right of right, 8 left of left.  False when the line is entirely outside.
    unsigned outcode(float x, float y, const UIRect &clip)
    {
        unsigned code = 0;
        if (y > static_cast<float>(clip.bottom))
            code = 2;
        else if (y < static_cast<float>(clip.top))
            code = 1;
        if (x > static_cast<float>(clip.right))
            code |= 4;
        else if (x < static_cast<float>(clip.left))
            code |= 8;
        return code;
    }
}

// public so that the differential test can run it next to the original
bool CuiLayer::clipLine(float &x1, float &y1, float &x2, float &y2, const UIRect &clip)
{
    unsigned code1 = outcode(x1, y1, clip);
    unsigned code2 = outcode(x2, y2, clip);
    while (code1 || code2)
    {
        if (code1 & code2)
            return false;
        const unsigned code = code1 ? code1 : code2;
        float x, y;
        if (code & 2)
        {
            y = static_cast<float>(clip.bottom);
            x = ((y - y1) * (x2 - x1)) / (y2 - y1) + x1;
        }
        else if (code & 1)
        {
            y = static_cast<float>(clip.top);
            x = ((y - y1) * (x2 - x1)) / (y2 - y1) + x1;
        }
        else
        {
            x = static_cast<float>((code & 4) ? clip.right : clip.left);
            y = ((y2 - y1) * (x - x1)) / (x2 - x1) + y1;
        }
        if (code == code1)
        {
            x1 = x;
            y1 = y;
            code1 = outcode(x1, y1, clip);
        }
        else
        {
            x2 = x;
            y2 = y;
            code2 = outcode(x2, y2, clip);
        }
    }
    return true;
}

// the lines are translated (with the -0.5 texel-centre offset), clipped to the canvas, their texture coordinates re-interpolated to the
// clipped ends, collected into two static vectors (lines / uvs) and handed to the line batch in one call
void CuiLayer::EngineCanvas::RenderLines(const UICanvas *src, int numLines, const UILine *lines, const UILine *uvs)
{
    TextureCanvas *texture = const_cast<TextureCanvas *>(static_cast<const TextureCanvas *>(src));
    Shader *shader = texture ? texture->GetShader() : nullptr;
    if (!shader)
    {
        shader = untexturedShader();                            // no texture: the untextured shader, and the pending batch is flushed
        CuiLayerRenderer::flush();
    }
    if (!shader)
        return;

    const UICanvasState &state = GetCurrentState();
    const float scale = 1.0f / 255.0f;
    const float argb[4] = { state.Color.a * scale, state.Color.r * scale, state.Color.g * scale, state.Color.b * scale };
    const float dx = static_cast<float>(state.Translation.x) - 0.5f;
    const float dy = static_cast<float>(state.Translation.y) - 0.5f;

    static std::vector<UILine> s_lines;
    static std::vector<UILine> s_uvs;
    s_lines.clear();
    s_uvs.clear();
    for (int i = 0; i < numLines; ++i)
    {
        const float ox1 = dx + lines[i].p1.x, oy1 = dy + lines[i].p1.y;
        const float ox2 = dx + lines[i].p2.x, oy2 = dy + lines[i].p2.y;
        float x1 = ox1, y1 = oy1, x2 = ox2, y2 = oy2;
        if (!CuiLayer::clipLine(x1, y1, x2, y2, state.ClippingRect))
            continue;
        UILine uv(UIFloatPoint(0.0f, 0.0f), UIFloatPoint(0.0f, 0.0f));
        if (uvs && src)
        {
            const UILine &t = uvs[i];
            // the original divides unguarded; a zero-length axis keeps the end's own coordinate here instead of a NaN
            const float du = t.p2.x - t.p1.x, dv = t.p2.y - t.p1.y;
            const float wx = ox2 - ox1, wy = oy2 - oy1;
            uv.p1.x = wx != 0.0f ? t.p2.x - ((ox2 - x1) * du) / wx : t.p1.x;
            uv.p2.x = wx != 0.0f ? ((x2 - ox1) * du) / wx + t.p1.x : t.p2.x;
            uv.p1.y = wy != 0.0f ? t.p2.y - ((oy2 - y1) * dv) / wy : t.p1.y;
            uv.p2.y = wy != 0.0f ? ((y2 - oy1) * dv) / wy + t.p1.y : t.p2.y;
        }
        s_lines.push_back(UILine(UIFloatPoint(x1, y1), UIFloatPoint(x2, y2)));
        s_uvs.push_back(uv);
    }
    if (!s_lines.empty())
        CuiLayerRenderer::addLines(shader, static_cast<int>(s_lines.size()), &s_lines[0], &s_uvs[0], argb);
}

// the strip as its consecutive segments through the line path (translation, clip, batch)
void CuiLayer::EngineCanvas::RenderLineStrip(const UICanvas *src, int pointCount, const UIFloatPoint *points)
{
    if (pointCount < 2)
        return;
    std::vector<UILine> lines;
    for (int i = 0; i + 1 < pointCount; ++i)
        lines.push_back(UILine(points[i], points[i + 1]));
    RenderLines(src, static_cast<int>(lines.size()), &lines[0], static_cast<const UILine *>(nullptr));
}

// the triangles as given (the caller has transformed them), drawn with the source canvas's shader or 2d_vertexcolora, in the current colour
void CuiLayer::EngineCanvas::RenderTriangles(const UICanvas *src, int triangleCount, const UITriangle *tris, const UITriangle *uvs)
{
    TextureCanvas *texture = const_cast<TextureCanvas *>(static_cast<const TextureCanvas *>(src));
    Shader *shader = texture ? texture->GetShader() : nullptr;
    if (!shader)
        shader = untexturedShader();
    if (!shader || triangleCount <= 0)
        return;
    const UIColor &c = GetCurrentState().Color;                 // on the canvas colour
    const float scale = 1.0f / 255.0f;
    const float argb[4] = { c.a * scale, c.r * scale, c.g * scale, c.b * scale };
    CuiLayerRenderer::addTriangles(shader, triangleCount, tris, uvs, argb);
}

void CuiLayer::EngineCanvas::Flush()
{
    UICanvas::Flush();
    CuiLayerRenderer::flush();
}

void CuiLayer::EngineCanvas::EndRendering()
{
    CuiLayerRenderer::flush();
}

// ------------------------------------------------------------------------------------------------------------------------ factories

UICanvas *CuiLayer::TextureCanvasFactory::createCanvas(const UINarrowString &canvasNamespace, const UINarrowString &name)
{
    return new TextureCanvas(canvasNamespace, name);
}

bool CuiLayer::StringFactory::GetLocalizedString(const UIString &key, UIString &out)
{
    static const char *const kSeparators = " \t\n";
    const std::string text = narrow(key);
    out.clear();

    size_t start = 0;
    for (;;)
    {
        const size_t sep = text.find_first_of(kSeparators, start);
        const std::string token = sep == std::string::npos ? text.substr(start) : text.substr(start, sep - start);
        if (token.empty())
            return true;
        if (token[0] == '@')
        {
            // "@table:key" -> StringId(table, key); "@key" uses the default table "ui"
            const size_t colon = token.find(':');
            StringId id;
            if (colon == std::string::npos)
                id = StringId("ui", token.substr(1));
            else
                id = StringId(token.substr(1, colon - 1), token.substr(colon + 1));
            Unicode::String value;
            LocalizationManager::getManager().getLocalizedStringValue(id, value);
            for (size_t i = 0; i < value.size(); ++i)
                out.push_back(static_cast<UIChar>(value[i]));
        }
        else
        {
            out += widen(token);
        }
        if (sep == std::string::npos)
            return true;
        const size_t next = text.find_first_not_of(kSeparators, sep);
        if (next == std::string::npos)
        {
            out += widen(text.substr(sep));
            return true;
        }
        out += widen(text.substr(sep, next - sep));
        start = next;
    }
}

// ---- CursorInterface ------------------------------------------------------------------------------------------------------------------------------

namespace
{
    bool s_cursorRefresh = false;                                 // the device cursor is set again (device reset, window activated)
    bool (*s_alwaysSetMouseCursor)() = nullptr;                   // ConfigClientUserInterface::getAlwaysSetMouseCursor

    bool alwaysSetMouseCursor() { return s_alwaysSetMouseCursor && s_alwaysSetMouseCursor(); }

    // Os's second activation hook
    void onWindowActivated() { s_cursorRefresh = true; }

    // the MAIN texture of the canvas the cursor's image comes from (the style's own fragment when it is ready, else the frame of the time)
    const Texture *cursorTexture(UITime time, const UICursor &cursor)
    {
        const UIImageStyle *const style = cursor.GetImageStyle();
        if (!style)
            return nullptr;
        const UIImageFragment *fragment = style->GetFragmentSelf();
        if (!fragment || !fragment->IsReadyToRender())
        {
            UIImageFrame *frame = nullptr;
            if (!style->GetFrame(time, frame) || !frame)
                return nullptr;
            fragment = frame;
        }
        CuiLayer::TextureCanvas *const canvas = dynamic_cast<CuiLayer::TextureCanvas *>(fragment->GetCanvas());
        if (!canvas)
            return nullptr;
        // (the source rectangle the original computes here is not used by its caller)
        Shader *const shader = canvas->GetShader();                            // when not loaded, then the use stamps
        const StaticShader *const staticShader = shader ? shader->getStaticShader() : nullptr;
        const Texture *texture = nullptr;
        if (staticShader && staticShader->getTexture(TAG_MAIN, texture))
            return texture;
        return nullptr;
    }
}

CuiLayer::CursorInterface::CursorInterface() : m_cursor(nullptr), m_texture(nullptr), m_blankTexture(nullptr), m_shown(true)
{
    if (TextureList::isInstalled())
        m_blankTexture = TextureList::fetch("texture/ui_cursor_blank.dds");
    Os::setActivated2HookFunction(&onWindowActivated);
}

CuiLayer::CursorInterface::~CursorInterface()
{
    Os::setActivated2HookFunction(nullptr);
    if (m_cursor)
    {
        m_cursor->Detach(nullptr);
        m_cursor = nullptr;
    }
    if (m_texture)
        m_texture->release();
    m_texture = nullptr;
    if (m_blankTexture)
        m_blankTexture->release();
    m_blankTexture = nullptr;
}

void CuiLayer::CursorInterface::setAlwaysSetMouseCursorQuery(bool (*query)()) { s_alwaysSetMouseCursor = query; }

void CuiLayer::CursorInterface::setCursor(UICursor *cursor)
{
    if (cursor == m_cursor)
        return;
    if (cursor)
        cursor->Attach(nullptr);
    if (m_cursor)
        m_cursor->Detach(nullptr);
    m_cursor = cursor;
}

void CuiLayer::CursorInterface::render(UITime time, UICursor *cursor, UICanvas &canvas, const UIPoint &mouse)
{
    if (Graphics::getApi())
        s_cursorRefresh = Graphics::wasDeviceReset() || s_cursorRefresh;
    bool failed = false;
    setCursor(cursor);
    if (!Graphics::getHardwareMouseCursorEnabled())
    {
        if (m_cursor)
        {
            canvas.Flush();
            m_cursor->Render(canvas, UIPoint(mouse.x - m_cursor->GetHotSpot().x, mouse.y - m_cursor->GetHotSpot().y));
        }
    }
    else
    {
        const Texture *texture = cursor ? cursorTexture(time, *m_cursor) : nullptr;
        bool shown = true;
        if (!texture)
        {
            texture = m_blankTexture;
            shown = false;
        }
        const int hotSpotX = cursor ? m_cursor->GetHotSpot().x : 0;
        const int hotSpotY = cursor ? m_cursor->GetHotSpot().y : 0;
        if (m_texture != texture || s_cursorRefresh || alwaysSetMouseCursor())
        {
            if (texture)
                texture->fetch();
            if (m_texture)
                m_texture->release();
            m_texture = texture;
            if (!texture || !Graphics::setMouseCursor(*texture, hotSpotX, hotSpotY))
                failed = true;
        }
        if (m_shown != shown || s_cursorRefresh || alwaysSetMouseCursor())
        {
            if (!Graphics::showMouseCursor(shown))
                failed = true;
            m_shown = shown;
        }
        if (failed)
            return;                                                            // the refresh is tried again next frame
    }
    s_cursorRefresh = false;
}
