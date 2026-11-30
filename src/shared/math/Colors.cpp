// Colors.cpp -- see Colors.h.
#include "Colors.h"

namespace
{
    // __ftol keeps a 64-bit truncated result; the callers store its low byte.
    inline uint8_t lowByte(double v) { return static_cast<uint8_t>(static_cast<int64_t>(v)); }
    const float oo255 = 0.003921569f;   // constant used by (float 1/255)
}

// ---- PackedArgb -------------------------------------------------------------------------------------------
const PackedArgb PackedArgb::solidGray   (255, 128, 128, 128);   // 0xff808080
const PackedArgb PackedArgb::solidWhite  (255, 255, 255, 255);
const PackedArgb PackedArgb::solidYellow (255, 255, 255, 0);
const PackedArgb PackedArgb::solidMagenta(255, 255, 0, 255);
const PackedArgb PackedArgb::solidRed    (255, 255, 0, 0);
const PackedArgb PackedArgb::solidGreen  (255, 0, 255, 0);
const PackedArgb PackedArgb::solidCyan   (255, 0, 255, 255);
const PackedArgb PackedArgb::solidBlue   (255, 0, 0, 255);
const PackedArgb PackedArgb::solidBlack  (255, 0, 0, 0);

// identical code, constructor and setArgb: alpha first, each channel = low byte of
// ftol(channel * 255.0)
static uint32_t pack(const VectorArgb &c)
{
    return (static_cast<uint32_t>(lowByte(static_cast<double>(c.a) * 255.0)) << 24) |
           (static_cast<uint32_t>(lowByte(static_cast<double>(c.r) * 255.0)) << 16) |
           (static_cast<uint32_t>(lowByte(static_cast<double>(c.g) * 255.0)) << 8) |
            static_cast<uint32_t>(lowByte(static_cast<double>(c.b) * 255.0));
}

PackedArgb::PackedArgb(const VectorArgb &argb) : m_argb(pack(argb)) {}
void PackedArgb::setArgb(const VectorArgb &argb) { m_argb = pack(argb); }

// channel = c1 + ftol((c2 - c1) * t), low byte only
PackedArgb PackedArgb::linearInterpolate(const PackedArgb &c1, const PackedArgb &c2, float t)
{
    auto lerp = [t](int a, int b) { return static_cast<uint8_t>(a + static_cast<int64_t>(static_cast<double>(b - a) * t)); };
    return PackedArgb(lerp(c1.getA(), c2.getA()), lerp(c1.getR(), c2.getR()), lerp(c1.getG(), c2.getG()), lerp(c1.getB(), c2.getB()));
}

// ---- PackedRgb --------------------------------------------------------------------------------------------
const PackedRgb PackedRgb::solidGray   (128, 128, 128);
const PackedRgb PackedRgb::solidWhite  (255, 255, 255);
const PackedRgb PackedRgb::solidYellow (255, 255, 0);
const PackedRgb PackedRgb::solidMagenta(255, 0, 255);
const PackedRgb PackedRgb::solidRed    (255, 0, 0);
const PackedRgb PackedRgb::solidGreen  (0, 255, 0);
const PackedRgb PackedRgb::solidCyan   (0, 255, 255);
const PackedRgb PackedRgb::solidBlue   (0, 0, 255);
const PackedRgb PackedRgb::solidBlack  (0, 0, 0);

// out = (alpha, r/255, g/255, b/255) with the float reciprocal constant 0.003921569
VectorArgb PackedRgb::convert(float alpha) const
{
    return VectorArgb(alpha, static_cast<float>(r) * oo255, static_cast<float>(g) * oo255, static_cast<float>(b) * oo255);
}

void PackedRgb::convert(const VectorArgb &c)
{
    r = lowByte(static_cast<double>(c.r) * 255.0);
    g = lowByte(static_cast<double>(c.g) * 255.0);
    b = lowByte(static_cast<double>(c.b) * 255.0);
}

PackedRgb PackedRgb::linearInterpolate(const PackedRgb &c1, const PackedRgb &c2, float t)
{
    auto lerp = [t](int a, int b) { return static_cast<uint8_t>(a + static_cast<int64_t>(static_cast<double>(b - a) * t)); };
    return PackedRgb(lerp(c1.r, c2.r), lerp(c1.g, c2.g), lerp(c1.b, c2.b));
}

// ---- VectorArgb -------------------------------------------------------------------------------------------
const VectorArgb VectorArgb::solidGray   (1.0f, 0.5f, 0.5f, 0.5f);
const VectorArgb VectorArgb::solidWhite  (1.0f, 1.0f, 1.0f, 1.0f);
const VectorArgb VectorArgb::solidYellow (1.0f, 1.0f, 1.0f, 0.0f);
const VectorArgb VectorArgb::solidMagenta(1.0f, 1.0f, 0.0f, 1.0f);
const VectorArgb VectorArgb::solidRed    (1.0f, 1.0f, 0.0f, 0.0f);
const VectorArgb VectorArgb::solidGreen  (1.0f, 0.0f, 1.0f, 0.0f);
const VectorArgb VectorArgb::solidCyan   (1.0f, 0.0f, 1.0f, 1.0f);
const VectorArgb VectorArgb::solidBlue   (1.0f, 0.0f, 0.0f, 1.0f);
const VectorArgb VectorArgb::solidBlack  (1.0f, 0.0f, 0.0f, 0.0f);

VectorArgb::VectorArgb(const PackedArgb &p)
    : a(static_cast<float>(p.getA()) * oo255), r(static_cast<float>(p.getR()) * oo255),
      g(static_cast<float>(p.getG()) * oo255), b(static_cast<float>(p.getB()) * oo255) {}

// clamped conversion (inline in the original callers)
uint32_t VectorArgb::convertToUint32() const
{
    auto ch = [](float v) { const uint32_t u = static_cast<uint32_t>(v * 255.0f); return u > 255u ? 255u : u; };
    return (ch(a) << 24) | (ch(r) << 16) | (ch(g) << 8) | ch(b);
}
