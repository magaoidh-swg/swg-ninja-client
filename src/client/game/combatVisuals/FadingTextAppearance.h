// FadingTextAppearance.h -- the appearance of a fly text (floating combat numbers / "evade" text above a creature): a unicode string with a colour that fades out
// over its lifetime.  TextAppearance is the abstract base (an Appearance that can be given a text and a colour).
//
#ifndef SWG_CLIENT_GAME_COMBATVISUALS_FADINGTEXTAPPEARANCE_H
#define SWG_CLIENT_GAME_COMBATVISUALS_FADINGTEXTAPPEARANCE_H

#include "Appearance.h"
#include "Colors.h"
#include "Sphere.h"
#include "Unicode.h"

namespace DPVS { class Object; }

class TextAppearance : public Appearance
{
public:
    TextAppearance();
    virtual ~TextAppearance() = 0;                              // slot 0 (the original vtable slot is __purecall; body)

    virtual void setText(const char *text) = 0;                 // slot 45
    virtual void setColor(const VectorArgb &color) = 0;         // slot 46
};

class FadingTextAppearance : public TextAppearance
{
public:
    static void setEnabled(bool enabled);
    static bool isEnabled();

    // The body of render after the enable test; installed by the combat library.  A null hook restores the UNIMPLEMENTED default.
    typedef void (*RenderHook)(const FadingTextAppearance &text);
    static void setRenderHook(RenderHook hook);
    static RenderHook getRenderHook();

    // text, colour (converted to the bytes r, g, b, a: each channel * 255, truncated), initial alpha, lifetime in seconds (0: no fading), the scale as raw float bits,
    // and whether the fly text renderer draws the text with the heavy weight (kept in m_flag)
    FadingTextAppearance(const Unicode::String &text, const VectorArgb &color, float alpha, float lifetime, uint32_t scaleBits, bool heavyWeight);
    virtual ~FadingTextAppearance();

    virtual const Sphere *getSphere() const;
    virtual float alter(float time);
    virtual void render() const;                                // slot 23 (the enable test, then the render hook, see the file header)
    virtual void setText(const char *text);
    virtual void setColor(const VectorArgb &color);
    virtual DPVS::Object *getDpvsObject() const;

    void setText(const Unicode::String &text);
    void setVisible(bool visible);                              // DPVS::Object property 7
    void setFading(bool fading) { m_fading = fading; }
    void setDistanceScaled(bool distanceScaled) { m_distanceScaled = distanceScaled; }

    const Unicode::String &getText() const { return m_text; }
    float getAlpha() const { return m_alpha; }
    float getFadeRate() const { return m_fadeRate; }
    uint32_t getColor() const { return m_color; }   // the bytes r, g, b, a (little endian word 0xAABBGGRR)
    uint32_t getScaleBits() const { return m_scaleBits; }
    bool getFading() const { return m_fading; }
    bool getFlag() const { return m_flag; }
    bool getDistanceScaled() const { return m_distanceScaled; }

private:
    FadingTextAppearance(const FadingTextAppearance &);
    FadingTextAppearance &operator=(const FadingTextAppearance &);

    Unicode::String m_text;        // +0x54
    float           m_alpha;       // +0x60
    float           m_fadeRate;    // +0x64
    uint32_t        m_color;       // +0x68 (pointer to the word in the original)
    uint32_t        m_scaleBits;   // +0x6c
    Sphere          m_sphere;      // +0x70
    DPVS::Object   *m_dpvsObject;  // +0x80
    bool            m_fading;      // +0x84
    bool            m_flag;        // +0x85
    bool            m_distanceScaled;   // +0x86
};

#endif
