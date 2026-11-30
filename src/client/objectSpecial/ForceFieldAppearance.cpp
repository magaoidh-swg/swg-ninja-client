// ForceFieldAppearance.cpp -- see ForceFieldAppearance.h.
#include "ForceFieldAppearance.h"

#include "AxialBox.h"
#include "ClientObjectServices.h"
#include "DynamicColorPolyPrimitive.h"
#include "X87Precision.h"

namespace
{
    const float cms_pi = 3.1415927f;
    const float cms_six = 6.0f;
    const float cms_pointFour = 0.4f;
    const float cms_one = 1.0f;
    const float cms_half = 0.5f;
    const float cms_alterNextFrame = 0.0f;

    inline double d(float v) { return static_cast<double>(v); }
    inline float f(double v) { return static_cast<float>(v); }

    // fld b; fsub a; fmul t; fadd a: one component of the linear interpolation
    inline double lerpComponent(const X87::Rounder &rd, double a, double b, double t) { return rd(rd(rd(b - a) * t) + a); }

}

// All six colours start as the colour given, then the force field colours are set; a DynamicColorPolyPrimitive (0x2c bytes in the original) of the
// polygon is attached and the DPVS object of its box is made.
ForceFieldAppearance::ForceFieldAppearance(const VertexList &verts, const VectorArgb &color)
: SimpleAppearance(),
  Tweakable(),
  m_time(0.0f),
  m_fade(0.0f),
  m_block(0.0f),
  m_lerpS(0.0f),
  m_lerpT(0.0f),
  m_lerpFade(0.0f),
  m_colorA(color),
  m_colorB(color),
  m_colorC(color),
  m_colorD(color),
  m_fadeColor(color),
  m_blockColor(color),
  m_dpvsObject(nullptr)
{
    const VectorArgb clearWhite(0.08f, 1.0f, 1.0f, 1.0f);                       // 0x3da3d70a, 1, 1, 1
    const VectorArgb transRed(0.85f, 0.3f, 0.02f, 0.01f);                       // 0x3f59999a, 0x3e99999a, 0x3ca3d70a, 0x3c23d70a
    const VectorArgb transBlue1(0.6f, 0.5f, 0.5f, 1.0f);                        // 0x3f19999a, 0x3f000000, 0x3f000000, 0x3f800000
    const VectorArgb transBlue2(0.6f, 0.45f, 0.45f, 1.0f);                      // 0x3f19999a, 0x3ee66666, 0x3ee66666, 0x3f800000
    const VectorArgb transBlue3(0.4f, 0.5f, 0.5f, 1.0f);                        // 0x3ecccccd, 0x3f000000, 0x3f000000, 0x3f800000
    const VectorArgb transBlue4(0.4f, 0.45f, 0.45f, 1.0f);                      // 0x3ecccccd, 0x3ee66666, 0x3ee66666, 0x3f800000

    ForceFieldAppearance::setLerpColors(transBlue1, transBlue2, transBlue3, transBlue4);       // not through the vtable
    ForceFieldAppearance::setFadeColor(clearWhite);
    ForceFieldAppearance::setBlockColor(transRed);

    attachPrimitive(new DynamicColorPolyPrimitive(*this, verts, color));
    AxialBox box;
    box.add(verts);
    m_dpvsObject = ClientObjectDpvs::createObject(this, box);
}

// The DPVS object is released, then the Tweakable and SimpleAppearance destructors run.
ForceFieldAppearance::~ForceFieldAppearance()
{
    ClientObjectDpvs::release(m_dpvsObject);
    m_dpvsObject = nullptr;
}

DPVS::Object *ForceFieldAppearance::getDpvsObject() const { return m_dpvsObject; }

// the primitive is altered (its result dropped), the time advances and the two oscillations are
//   lerpS = (cos(pi * time * 6) + 1) * 0.5      lerpT = (cos(time * pi * 0.4) + 1) * 0.5
// computed on the x87 stack at the precision control the thread runs at (fcos is not affected by it); the primitive then gets the new colour.  Answer: alter again next frame.
float ForceFieldAppearance::alter(float time)
{
    SimpleAppearance::alter(time);                                              // the result is dropped (fstp st(0))
    float newTime = m_time;
    float lerpS = 0.0f;
    float lerpT = 0.0f;
#if defined(_M_IX86)
    const float pi = cms_pi, six = cms_six, pointFour = cms_pointFour, one = cms_one, half = cms_half;     // locals: the inline assembler addresses them
    __asm
    {
        fld dword ptr [time]
        fadd dword ptr [newTime]
        fst dword ptr [newTime]
        fld dword ptr [pi]
        fmul st(0), st(1)
        fmul dword ptr [six]
        fcos
        fadd dword ptr [one]
        fmul dword ptr [half]
        fstp dword ptr [lerpS]
        fmul dword ptr [pi]
        fmul dword ptr [pointFour]
        fcos
        fadd dword ptr [one]
        fmul dword ptr [half]
        fstp dword ptr [lerpT]
    }
#else
    {
        const X87::Rounder rd;
        const double sum = rd(d(time) + d(newTime));
        newTime = f(sum);
        lerpS = f(rd(rd(std::cos(rd(rd(d(cms_pi) * sum) * d(cms_six))) + d(cms_one)) * d(cms_half)));
        lerpT = f(rd(rd(std::cos(rd(rd(sum * d(cms_pi)) * d(cms_pointFour))) + d(cms_one)) * d(cms_half)));
    }
#endif
    m_time = newTime;                                                           // +0x5c
    m_lerpS = lerpS;                                                            // +0x68
    m_lerpT = lerpT;                                                            // +0x6c

    if (DynamicColorPolyPrimitive *const primitive = dynamic_cast<DynamicColorPolyPrimitive *>(getPrimitive()))
        primitive->setColor(getColor());                                        // slots 52 and 23
    return cms_alterNextFrame;
}

// not drawn once the field is completely faded out (the compare is "fade < 1"; an unordered value is not drawn either)
void ForceFieldAppearance::render() const
{
    if (m_fade < 1.0f)
        SimpleAppearance::render();
}

float ForceFieldAppearance::getTweakValue(int whichTweak)
{
    if (whichTweak == 0)
        return m_fade;
    if (whichTweak == 1)
        return m_block;
    return 0.0f;
}

// the Tweakable vtable's slot 2; the subobject's +8 / +0xc are +0x60 / +0x64 of the appearance
void ForceFieldAppearance::setTweakParameter(int whichTweak, float value)
{
    if (whichTweak == 0)
        m_fade = value;
    else if (whichTweak == 1)
        m_block = value;
}

void ForceFieldAppearance::setLerpColors(VectorArgb a, VectorArgb b, VectorArgb c, VectorArgb d4)
{
    m_colorA = a;
    m_colorB = b;
    m_colorC = c;
    m_colorD = d4;
}

void ForceFieldAppearance::setFadeColor(VectorArgb color) { m_fadeColor = color; }

void ForceFieldAppearance::setBlockColor(VectorArgb color) { m_blockColor = color; }

// lerp(lerp(A, B, lerpS), lerp(C, D, lerpS), lerpT), then toward the block colour by the block value when it is above zero, else toward the fade colour by the fade
// value (a value that is not above zero, an unordered one included, takes the fade branch); every step is "(to - from) * t + from".  The machine code stores some results as floats
// (the four components of lerp(C, D), the red, green and blue of lerp(A, B), the alpha, red and green of the mix and every component of the answer) and keeps two in the x87
// registers: the alpha of lerp(A, B) and the blue of the mix.  At 24 bit precision a register holds a float's worth of significand anyway; at 53 bit it does not, and the value
// that is not rounded to a float feeds the next step (the differential test runs both precisions).
VectorArgb ForceFieldAppearance::getColor() const
{
    const X87::Rounder rd;
    const double s = d(m_lerpS);
    const double t = d(m_lerpT);
    // lerp(A, B, s): alpha in a register, red, green, blue stored
    const double ab_a = lerpComponent(rd, d(m_colorA.a), d(m_colorB.a), s);
    const float ab_r = f(lerpComponent(rd, d(m_colorA.r), d(m_colorB.r), s));
    const float ab_g = f(lerpComponent(rd, d(m_colorA.g), d(m_colorB.g), s));
    const float ab_b = f(lerpComponent(rd, d(m_colorA.b), d(m_colorB.b), s));
    // lerp(C, D, s): everything stored
    const float cd_a = f(lerpComponent(rd, d(m_colorC.a), d(m_colorD.a), s));
    const float cd_r = f(lerpComponent(rd, d(m_colorC.r), d(m_colorD.r), s));
    const float cd_g = f(lerpComponent(rd, d(m_colorC.g), d(m_colorD.g), s));
    const float cd_b = f(lerpComponent(rd, d(m_colorC.b), d(m_colorD.b), s));
    // the mix by lerpT: alpha, red, green stored, blue in a register
    const float mix_a = f(lerpComponent(rd, ab_a, d(cd_a), t));
    const float mix_r = f(lerpComponent(rd, d(ab_r), d(cd_r), t));
    const float mix_g = f(lerpComponent(rd, d(ab_g), d(cd_g), t));
    const double mix_b = lerpComponent(rd, d(ab_b), d(cd_b), t);
    // toward the block colour (a block above zero) or the fade colour
    const bool block = m_block > 0.0f;
    const VectorArgb &toward = block ? m_blockColor : m_fadeColor;
    const double w = d(block ? m_block : m_fade);
    return VectorArgb(f(lerpComponent(rd, d(mix_a), d(toward.a), w)), f(lerpComponent(rd, d(mix_r), d(toward.r), w)), f(lerpComponent(rd, d(mix_g), d(toward.g), w)),
                      f(lerpComponent(rd, mix_b, d(toward.b), w)));
}
