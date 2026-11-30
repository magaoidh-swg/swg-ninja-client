// Colors.h -- PackedArgb, PackedRgb and VectorArgb colour value types.
#ifndef SWG_SHARED_MATH_COLORS_H
#define SWG_SHARED_MATH_COLORS_H

#include "MathCommon.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class VectorArgb;

class PackedArgb
{
public:
    static const PackedArgb solidBlack, solidBlue, solidCyan, solidGray, solidGreen, solidRed, solidMagenta, solidYellow, solidWhite;

    PackedArgb() : m_argb(0) {}
    PackedArgb(uint32_t argb) : m_argb(argb) {}
    PackedArgb(uint8_t a, uint8_t r, uint8_t g, uint8_t b) : m_argb(convert(a, r, g, b)) {}
    PackedArgb(const VectorArgb &argb);
    void setArgb(const VectorArgb &argb);

    uint32_t getArgb() const { return m_argb; }
    uint8_t getA() const { return static_cast<uint8_t>(m_argb >> 24); }
    uint8_t getR() const { return static_cast<uint8_t>(m_argb >> 16); }
    uint8_t getG() const { return static_cast<uint8_t>(m_argb >> 8); }
    uint8_t getB() const { return static_cast<uint8_t>(m_argb); }
    void setArgb(uint32_t argb) { m_argb = argb; }
    void setArgb(uint8_t a, uint8_t r, uint8_t g, uint8_t b) { m_argb = convert(a, r, g, b); }
    void setA(uint8_t a) { m_argb = (static_cast<uint32_t>(a) << 24) | (m_argb & 0x00ffffffu); }
    void setR(uint8_t r) { m_argb = (static_cast<uint32_t>(r) << 16) | (m_argb & 0xff00ffffu); }
    void setG(uint8_t g) { m_argb = (static_cast<uint32_t>(g) << 8) | (m_argb & 0xffff00ffu); }
    void setB(uint8_t b) { m_argb = static_cast<uint32_t>(b) | (m_argb & 0xffffff00u); }
    bool operator==(const PackedArgb &r) const { return m_argb == r.m_argb; }
    bool operator!=(const PackedArgb &r) const { return m_argb != r.m_argb; }

    // cdecl, result by value
    static PackedArgb linearInterpolate(const PackedArgb &c1, const PackedArgb &c2, float t);

private:
    static uint32_t convert(uint8_t a, uint8_t r, uint8_t g, uint8_t b)
    {
        return (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) | b;
    }
    uint32_t m_argb;
};

class PackedRgb
{
public:
    static const PackedRgb solidBlack, solidBlue, solidCyan, solidGray, solidGreen, solidRed, solidMagenta, solidYellow, solidWhite;

    uint8_t r, g, b;

    PackedRgb() : r(0), g(0), b(0) {}
    PackedRgb(uint8_t nr, uint8_t ng, uint8_t nb) : r(nr), g(ng), b(nb) {}

    VectorArgb convert(float alpha = 1.0f) const;
    void convert(const VectorArgb &color);
    uint32_t asUint32() const { return (static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) | b; }
    bool operator==(const PackedRgb &o) const { return r == o.r && g == o.g && b == o.b; }
    bool operator!=(const PackedRgb &o) const { return !(*this == o); }
    static PackedRgb linearInterpolate(const PackedRgb &c1, const PackedRgb &c2, float t);
};

class VectorArgb
{
public:
    static const VectorArgb solidBlack, solidBlue, solidCyan, solidGray, solidGreen, solidRed, solidMagenta, solidYellow, solidWhite;

    float a, r, g, b;

    constexpr VectorArgb() : a(1.0f), r(0.0f), g(0.0f), b(0.0f) {}
    constexpr VectorArgb(float na, float nr, float ng, float nb) : a(na), r(nr), g(ng), b(nb) {}
    VectorArgb(const PackedArgb &argb);

    void set(float na, float nr, float ng, float nb) { a = na; r = nr; g = ng; b = nb; }
    float rgbIntensity() const { return std::fabs(r) * 0.30f + std::fabs(g) * 0.59f + std::fabs(b) * 0.11f; }
    bool operator==(const VectorArgb &o) const { return a == o.a && r == o.r && g == o.g && b == o.b; }
    bool operator!=(const VectorArgb &o) const { return !(*this == o); }
    VectorArgb operator*(float s) const { return VectorArgb(a * s, r * s, g * s, b * s); }
    VectorArgb operator+(const VectorArgb &o) const { return VectorArgb(a + o.a, r + o.r, g + o.g, b + o.b); }
    static VectorArgb linearInterpolate(const VectorArgb &c1, const VectorArgb &c2, float t)
    {
        return VectorArgb(c1.a + (c2.a - c1.a) * t, c1.r + (c2.r - c1.r) * t, c1.g + (c2.g - c1.g) * t, c1.b + (c2.b - c1.b) * t);
    }
    uint32_t convertToUint32() const;
};

SWG_PORTABLE_LAYOUT(sizeof(PackedArgb) == 4, "PackedArgb is one dword");
SWG_PORTABLE_LAYOUT(sizeof(PackedRgb) == 3, "PackedRgb is three bytes");
SWG_PORTABLE_LAYOUT(sizeof(VectorArgb) == 16, "VectorArgb is four floats");

#endif
