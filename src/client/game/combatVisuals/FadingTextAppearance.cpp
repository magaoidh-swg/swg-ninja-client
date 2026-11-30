// FadingTextAppearance.cpp -- see FadingTextAppearance.h.
#include "FadingTextAppearance.h"

#include "ClientObjectServices.h"
#include "LightsaberExternals.h"
#include "UnicodeUtils.h"
#include "X87Precision.h"
#include "ClientX87.h"

namespace
{
    bool s_enabled = false;
    FadingTextAppearance::RenderHook s_renderHook = nullptr;

    // the low byte of ftol(channel * 255.0): the product is rounded to the precision control, the conversion truncates and keeps the low byte of the
    // 64 bit result (NaN, infinities and values outside the 64 bit range convert to 0x8000000000000000: low byte 0)
    uint8_t channelByte(float channel)
    {
        const X87::Rounder rd;
        const double scaled = rd(static_cast<double>(channel) * 255.0);
        if (!(scaled > -9.2233720368547758e18 && scaled < 9.2233720368547758e18))
            return 0;
        return static_cast<uint8_t>(static_cast<int64_t>(scaled));
    }

    // the bytes r, g, b, a of a VectorArgb {a, r, g, b} (stores [1], [2], [3], [0] in that order)
    uint32_t packRgba(const VectorArgb &c)
    {
        return static_cast<uint32_t>(channelByte(c.r)) | (static_cast<uint32_t>(channelByte(c.g)) << 8) | (static_cast<uint32_t>(channelByte(c.b)) << 16) |
               (static_cast<uint32_t>(channelByte(c.a)) << 24);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------
// TextAppearance

TextAppearance::TextAppearance() : Appearance(nullptr) {}

TextAppearance::~TextAppearance() {}

// ---------------------------------------------------------------------------------------------------------------------------------
// FadingTextAppearance

void FadingTextAppearance::setEnabled(bool enabled) { s_enabled = enabled; }
bool FadingTextAppearance::isEnabled() { return s_enabled; }
void FadingTextAppearance::setRenderHook(RenderHook hook) { s_renderHook = hook; }
FadingTextAppearance::RenderHook FadingTextAppearance::getRenderHook() { return s_renderHook; }

FadingTextAppearance::FadingTextAppearance(const Unicode::String &text, const VectorArgb &color, float alpha, float lifetime, uint32_t scaleBits, bool heavyWeight)
: TextAppearance(),
  m_text(text),
  m_alpha(alpha),
  m_fadeRate(0.0f),
  m_color(packRgba(color)),
  m_scaleBits(scaleBits),
  m_sphere(),
  m_dpvsObject(nullptr),
  m_fading(true),
  m_flag(heavyWeight),
  m_distanceScaled(true)
{
    // lifetime == 0 (not fading): rate 0; otherwise alpha / lifetime, rounded the way the x87 divide rounds (a NaN lifetime divides)
    if (lifetime == 0.0f)
        m_fadeRate = 0.0f;
    else
    {
        // the divide runs on the x87 stack and the quotient is rounded to float only when it is stored
        m_fadeRate = ClientX87::fadeRate(alpha, lifetime);   // the same instructions as an ml64 routine
    }
    DPVS::Model *const model = ClientObjectDpvs::getEmptyModel();
    m_dpvsObject = ClientObjectDpvs::createObject(this, model);
    ClientObjectDpvs::release(model);
}

FadingTextAppearance::~FadingTextAppearance()
{
    ClientObjectDpvs::release(m_dpvsObject);
    m_dpvsObject = nullptr;
}

// the zero sphere
const Sphere *FadingTextAppearance::getSphere() const { return &m_sphere; }

// the alpha runs down at m_fadeRate per second while fading; the text asks to be altered every frame
float FadingTextAppearance::alter(float time)
{
    if (m_fading)
    {
        // alpha - time * rate on the x87 stack; the product is not rounded to float before the subtraction (no float overflow)
        m_alpha = ClientX87::fadeAlpha(time, m_fadeRate, m_alpha);
    }
    return 0.0f;
}

DPVS::Object *FadingTextAppearance::getDpvsObject() const { return m_dpvsObject; }

void FadingTextAppearance::render() const
{
    if (!s_enabled)
        return;
    if (s_renderHook)
    {
        s_renderHook(*this);
        return;
    }
    LightsaberExternals::unimplemented("FadingTextAppearance::render: no render hook is installed (the fly text renderer of src/client/cuiGame/combat); the fly text is not drawn");
}

// the narrow text widened, then the wide overload
void FadingTextAppearance::setText(const char *text) { setText(Unicode::narrowToWide(text)); }

// basic_string::assign
void FadingTextAppearance::setText(const Unicode::String &text) { m_text = text; }

void FadingTextAppearance::setColor(const VectorArgb &color) { m_color = packRgba(color); }

void FadingTextAppearance::setVisible(bool visible) { ClientObjectDpvs::setProperty(m_dpvsObject, 7, visible); }
