// CuiWidgetGroundRadar.cpp -- see CuiWidgetGroundRadar.h.
#include "CuiWidgetGroundRadar.h"
#include "Log.h"

#include "CuiWidgetGroundRadarHost.h"
#include "GroundRadarCrtFormat.h"

#include "Colors.h"
#include "Shader.h"
#include "UIPalette.h"
#include "UITextStyle.h"
#include "UITextStyleManager.h"
#include "X87Precision.h"

#include <cmath>
#include <cstdio>

const char *const CuiWidgetGroundRadar::TypeName = "CuiWidgetGroundRadar";
const UILowerString CuiWidgetGroundRadar::PropertyName::TextStyle("TextStyle");                      // <- "TextStyle"

namespace
{
    // The size of the radar texture (RadarShaderInfo +4: constructor stores 0x80)
    const int kRadarTextureSize = 0x80;
    // the radius the terrain renderer is asked for is 1.1 * range: `fmul dword ptr`, a FLOAT operand (0x3f8ccccd = 1.10000002f).
    // The double 1.1 gives a different radius for about a quarter of the integer ranges (3, 6, 7, 9, 12, ...).
    const float kRequestedRangeFactor = 1.1f;
    // the clear colour fallback when the palette has no "back2": VectorArgb::solidMagenta (a = 1, r = 1, g = 0, b = 1)
    const float kMagenta[4] = { 1.0f, 1.0f, 0.0f, 1.0f };

    const char kDirectionChars[4] = { 'N', 'E', 'S', 'W' };        // 0x4e 0x45 0x53 0x57 stored by the constructor
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// RadarShaderInfo

CuiWidgetGroundRadar::RadarShaderInfo::RadarShaderInfo()
: m_shader(nullptr),
  m_shaderSize(kRadarTextureSize),
  m_range(0.0f),
  m_origin(0.0f, 0.0f, 0.0f),
  m_worldSize(0.0f),
  m_center(0.0f, 0.0f, 0.0f),
  m_rangeString()
{
}

CuiWidgetGroundRadar::RadarShaderInfo::~RadarShaderInfo()
{
    if (m_shader)
    {
        m_shader->release();
        m_shader = nullptr;
    }
}

void CuiWidgetGroundRadar::RadarShaderInfo::updateUVs()
{
    if (m_worldSize == 0.0f)
        return;
    const X87::Rounder r;
    // the two float locals of the machine code (fstp dword): center - origin on x and z
    const float tx = static_cast<float>(r(static_cast<double>(m_center.x) - static_cast<double>(m_origin.x)));
    const float tz = static_cast<float>(r(static_cast<double>(m_center.z) - static_cast<double>(m_origin.z)));
    const float inverse = static_cast<float>(r(1.0 / static_cast<double>(m_worldSize)));
    const double range = m_range;
    // the southwest corner of the texture is (0, 0): the texture is flipped vertically
    const float u0 = static_cast<float>(r(r(static_cast<double>(tx) - range) * inverse));
    const float v0 = static_cast<float>(r(r(static_cast<double>(tz) + range) * inverse));
    const float u1 = static_cast<float>(r(r(static_cast<double>(tx) + range) * inverse));
    const float v2 = static_cast<float>(r(r(static_cast<double>(tz) - range) * inverse));
    m_quadUVs[0] = UIFloatPoint(u0, v0);             // +28 +2c
    m_quadUVs[1] = UIFloatPoint(u1, v0);             // +30 +34
    m_quadUVs[2] = UIFloatPoint(u1, v2);             // +38 +3c
    m_quadUVs[3] = UIFloatPoint(u0, v2);             // +40 +44
}

bool CuiWidgetGroundRadar::RadarShaderInfo::update(const Vector &center, float range, ClientProceduralTerrainAppearance *appearance, bool force, bool clip,
                                                   const float clearColor[4], bool drawTerrain)
{
    const X87::Rounder r;
    const double rangeD = range;
    bool regenerate = true;
    if (m_range == range && !force)
    {
        // the square [center - range, center + range] must lie inside the valid square (fcomp / fcompp tests)
        const bool insideLow = !(r(static_cast<double>(center.x) - rangeD) < static_cast<double>(m_origin.x)) &&
                               !(r(static_cast<double>(center.z) - rangeD) < static_cast<double>(m_origin.z));
        const double highX = r(static_cast<double>(m_origin.x) + static_cast<double>(m_worldSize));
        const double highZ = r(static_cast<double>(m_origin.z) + static_cast<double>(m_worldSize));
        // fcompp + test ah, 0x41 + jnp: regenerate when (origin + size) <= (range + center); an unordered operand does not
        const bool insideHigh = !(highX <= r(rangeD + static_cast<double>(center.x))) && !(highZ <= r(rangeD + static_cast<double>(center.z)));
        if (insideLow && insideHigh)
            regenerate = false;
        // fcomp + test ah, 5 + jnp: regenerate when (center - range) < origin; an unordered operand does not (the C0 | C2 | C3 pattern has even parity)
    }
    if (!regenerate)
    {
        if (m_center.x == center.x && m_center.y == center.y && m_center.z == center.z)
        {
            m_center = center;                                    // the original stores the same values again
            return false;
        }
        m_center = center;
        updateUVs();
        return false;                                            // no new texture
    }

    // a new texture: the label first ("%2.0f m" through sprintf into 32 bytes, the range promoted to double; the 2005 CRT rounds half up)
    const std::string label = GroundRadarCrtFormat::fixed(rangeD, 0, 2) + " m";
    m_rangeString.clear();
    for (size_t i = 0; i < label.size() && i < 31; ++i)
        m_rangeString.push_back(static_cast<UIChar>(static_cast<unsigned char>(label[i])));

    const float requestedRange = static_cast<float>(r(rangeD * static_cast<double>(kRequestedRangeFactor)));     // fld range ; fmul dword 1.1f ; fstp dword
    CuiWidgetGroundRadarHost::RadarMapResult result;
    if (appearance)
    {
        CuiWidgetGroundRadarHost::Services &host = CuiWidgetGroundRadarHost::services();
        if (host.generateRadarMap)
            host.generateRadarMap(*appearance, center, requestedRange, m_shaderSize, result, clip, clearColor, drawTerrain);
        else
            CuiWidgetGroundRadarHost::generateRadarMap(*appearance, center, requestedRange, m_shaderSize, result, clip, clearColor, drawTerrain);
    }
    {
        static int s_reports = 0;                                // diagnostic (not in the original), the first 3 new textures
        if (s_reports < 3)
        {
            ++s_reports;
            Log::write("[radardiag] new radar texture: appearance=%p drawTerrain=%d size=%d shader=%p", static_cast<const void *>(appearance), drawTerrain ? 1 : 0,
                         m_shaderSize, static_cast<const void *>(result.shader));
        }
    }
    if (m_shader)
    {
        m_shader->release();
        m_shader = nullptr;
    }
    m_shader = result.shader;
    m_range = range;
    m_worldSize = requestedRange + requestedRange;
    m_origin = Vector(result.x, result.y, result.z);
    m_center = center;
    updateUVs();
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// CuiWidgetGroundRadar

CuiWidgetGroundRadar::CuiWidgetGroundRadar()
: UIWidget(),
  m_textStyle(nullptr),
  m_angle(0.0f),
  m_lastSize(0, 0),
  m_clipToCircle(true),
  m_radarShaderInfo(),
  m_shaderIsCleared(false)
{
    for (int i = 0; i < 4; ++i)
        m_compassText[i].assign(1, static_cast<UIChar>(kDirectionChars[i]));
}

CuiWidgetGroundRadar::~CuiWidgetGroundRadar()
{
    m_textStyle = nullptr;                                             // *(this + 0x104) = 0
}

const char *CuiWidgetGroundRadar::GetTypeName() const
{
    return TypeName;
}

UIBaseObject *CuiWidgetGroundRadar::Clone() const
{
    return new CuiWidgetGroundRadar;
}

UIStyle *CuiWidgetGroundRadar::GetStyle() const
{
    return nullptr;
}

void CuiWidgetGroundRadar::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::TextStyle);
    UIWidget::GetPropertyNames(in, forCopy);
}

bool CuiWidgetGroundRadar::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::TextStyle)
    {
        m_textStyle = UITextStyleManager::GetInstance().GetTextStyle(value);
        UIWidget::SetProperty(name, value);                           // the result is dropped
        if (m_textStyle)
            return true;
    }
    return UIWidget::SetProperty(name, value);
}

bool CuiWidgetGroundRadar::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::TextStyle && m_textStyle)
    {
        value = m_textStyle->GetFontName();                           // the string at style +0x430, assigned character by character
        return true;
    }
    return UIWidget::GetProperty(name, value);
}

void CuiWidgetGroundRadar::setAngle(float angle, bool force)
{
    if (!force && angle == m_angle)
        return;
    m_angle = angle;

    const X87::Rounder r;
    const int halfWidth = GetSize().x / 2;                            // cdq / sub / sar: the truncating halves
    const int halfHeight = GetSize().y / 2;
    const int radius = halfHeight < halfWidth ? halfHeight : halfWidth;    // [ebp-4] (height / 2) when it is the smaller, else width / 2
    const double m = radius;

    // fcos / fsin of the negated angle, each stored as a float (fstp dword [ebp+8] / [ebp+0xc])
    const double negated = -static_cast<double>(angle);
    const float c = static_cast<float>(std::cos(negated));
    const float s = static_cast<float>(std::sin(negated));
    const int rc = UIFtol(r(static_cast<double>(c) * m));             // __ftol of the x87 product
    const int rs = UIFtol(r(static_cast<double>(s) * m));

    // Nx = Ey = -Sx = -Wy = r sin(-a)  and  Ny = Wx = -Sy = -Ex = -r cos(-a)  (the integer table +148 .. +164)
    m_compassPoints[CP_N] = UIPoint(rs, -rc);
    m_compassPoints[CP_E] = UIPoint(rc, rs);
    m_compassPoints[CP_S] = UIPoint(-rs, rc);
    m_compassPoints[CP_W] = UIPoint(-rc, -rs);

    // the float table: (-m * c) - (-m * s) and (-m * s) + (-m * c), each product and the sum rounded to the precision control
    const double negM = -m;
    const double mc = r(negM * static_cast<double>(c));
    const double ms = r(negM * static_cast<double>(s));
    const float x = static_cast<float>(r(mc - ms));                   // +168 (and +174)
    const float y = static_cast<float>(r(ms + mc));                   // +16c (and +180)
    m_quadPoints[0] = UIFloatPoint(x, y);                             // +168 +16c
    m_quadPoints[1] = UIFloatPoint(-y, x);                            // +170 +174
    m_quadPoints[2] = UIFloatPoint(-x, -y);                           // +178 +17c
    m_quadPoints[3] = UIFloatPoint(y, -x);                            // +180 +184
}

double CuiWidgetGroundRadar::getPixelsToWorldRatio() const
{
    if (m_radarShaderInfo.m_range == 0.0f)
        return 0.0;
    const X87::Rounder r;
    const double twice = r(static_cast<double>(m_radarShaderInfo.m_range) + static_cast<double>(m_radarShaderInfo.m_range));
    return r(static_cast<double>(GetSize().x) / twice);               // fild width ; fld range ; fadd st0, st0 ; fdivp
}

bool CuiWidgetGroundRadar::updateRadarShader(const Vector &center, float range, ClientProceduralTerrainAppearance *appearance, bool force)
{
    if (!HasAttribute(BF_Enabled) && m_shaderIsCleared)
    {
        // a disabled radar that already cleared its texture only follows the center (the fast path)
        const X87::Rounder r;
        m_radarShaderInfo.m_origin.x = static_cast<float>(r(static_cast<double>(center.x) - static_cast<double>(range)));    // +194
        m_radarShaderInfo.m_origin.z = static_cast<float>(r(static_cast<double>(center.z) - static_cast<double>(range)));    // +19c
        m_radarShaderInfo.m_center = center;                          // +1a4 .. +1ac
        m_radarShaderInfo.m_range = range;                            // +190
        return false;
    }

    float color[4] = { kMagenta[0], kMagenta[1], kMagenta[2], kMagenta[3] };
    {
        static const UILowerString paletteEntry("back2");
        UIColor uiColor;
        const UIPalette *palette = UIPalette::GetDefaultPalette();
        if (palette && palette->GetColor(paletteEntry, uiColor))
        {
            const VectorArgb converted(PackedArgb(uiColor.a, uiColor.r, uiColor.g, uiColor.b));
            color[0] = converted.a;
            color[1] = converted.r;
            color[2] = converted.g;
            color[3] = converted.b;
        }
    }

    if (HasAttribute(BF_Enabled))
    {
        m_shaderIsCleared = false;                                    // +1e0
        return m_radarShaderInfo.update(center, range, appearance, force, m_clipToCircle, color, true);
    }
    if (!m_shaderIsCleared)
    {
        m_shaderIsCleared = true;
        return m_radarShaderInfo.update(center, range, appearance, true, m_clipToCircle, color, false);
    }
    return false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------
// Render

void CuiWidgetGroundRadar::computeQuadVertices(const UIPoint &worldLocation, QuadVertices &out) const
{
    // the centre is world x + width / 2, world y + height / 2 (integers); each corner is float(centre) + quadPoints[i]
    const int centerX = worldLocation.x + GetSize().x / 2;
    const int centerY = worldLocation.y + GetSize().y / 2;
    for (int i = 0; i < 4; ++i)
    {
        out.x[i] = static_cast<float>(centerX) + m_quadPoints[i].x;
        out.y[i] = static_cast<float>(centerY) + m_quadPoints[i].y;
    }
}

void CuiWidgetGroundRadar::Render(UICanvas &) const
{
    // the quad corners are regenerated when the size changed since the last draw
    if (m_lastSize.x != GetSize().x || m_lastSize.y != GetSize().y)
    {
        const_cast<CuiWidgetGroundRadar *>(this)->setAngle(m_angle, true);
        m_lastSize = GetSize();
    }
    CuiWidgetGroundRadarHost::Services &host = CuiWidgetGroundRadarHost::services();
    if (host.flushRenderQueue)
        host.flushRenderQueue();
    else
        CuiWidgetGroundRadarHost::flushRenderQueue();

    const UIPoint world = GetWorldLocation();
    if (!m_radarShaderInfo.m_shader)
        return;
    {
        // diagnostic (not in the original): where the terrain quad is drawn, logged when it moves (the world replay test samples the screenshot there)
        static UIPoint s_lastLocation(-1, -1);
        static UISize s_lastSize(-1, -1);
        if (world.x != s_lastLocation.x || world.y != s_lastLocation.y || GetSize().x != s_lastSize.x || GetSize().y != s_lastSize.y)
        {
            s_lastLocation = world;
            s_lastSize = GetSize();
            Log::write("[radardiag] radar widget drawn at %d %d size %d %d", static_cast<int>(world.x), static_cast<int>(world.y), static_cast<int>(GetSize().x),
                       static_cast<int>(GetSize().y));
        }
    }

    QuadVertices vertices;
    computeQuadVertices(world, vertices);
    CuiWidgetGroundRadarHost::RadarQuad quad;
    for (int i = 0; i < 4; ++i)
    {
        quad.x[i] = vertices.x[i];
        quad.y[i] = vertices.y[i];
        quad.u0[i] = m_radarShaderInfo.m_quadUVs[i].x;                // +0x1b0 + 8 i
        quad.v0[i] = m_radarShaderInfo.m_quadUVs[i].y;
    }
    // texture coordinate set 1: the whole mask texture (static: (0,0) (1,0) (1,1) (0,1))
    static const float maskU[4] = { 0.0f, 1.0f, 1.0f, 0.0f };
    static const float maskV[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
    for (int i = 0; i < 4; ++i)
    {
        quad.u1[i] = maskU[i];
        quad.v1[i] = maskV[i];
    }
    quad.color = PackedArgb::solidWhite.getArgb();
    if (host.drawRadarQuad)
        host.drawRadarQuad(*m_radarShaderInfo.m_shader, quad);
    else
        CuiWidgetGroundRadarHost::drawRadarQuad(*m_radarShaderInfo.m_shader, quad);
}
