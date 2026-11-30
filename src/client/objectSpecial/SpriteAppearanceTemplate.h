// SpriteAppearanceTemplate.h -- the 'QUAD' / 'SPRT' appearance template: the sphere (centre, radius), the colour and the shader of a SpriteAppearance.
//
#ifndef SWG_CLIENT_OBJECTSPECIAL_SPRITEAPPEARANCETEMPLATE_H
#define SWG_CLIENT_OBJECTSPECIAL_SPRITEAPPEARANCETEMPLATE_H

#include "AppearanceTemplate.h"
#include "Colors.h"
#include "Vector.h"
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Iff;
class ShaderTemplate;

class SpriteAppearanceTemplate : public AppearanceTemplate
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static AppearanceTemplate *create(const char *fileName, Iff *iff);

    SpriteAppearanceTemplate(const char *fileName, Iff *iff);
    virtual ~SpriteAppearanceTemplate();

    virtual Appearance *createAppearance() const;

    const Vector &getCenter() const { return m_center; }
    float getRadius() const { return m_radius; }
    const VectorArgb &getColor() const { return m_color; }
    const ShaderTemplate *getShaderTemplate() const { return m_shaderTemplate; }

private:
    SpriteAppearanceTemplate();
    SpriteAppearanceTemplate(const SpriteAppearanceTemplate &);
    SpriteAppearanceTemplate &operator=(const SpriteAppearanceTemplate &);

    void load(Iff *iff);
    void load_0000(Iff *iff);

    Vector                m_center;          // +0x20
    float                 m_radius;          // +0x2c
    VectorArgb            m_color;           // +0x30
    const ShaderTemplate *m_shaderTemplate;  // +0x40
};

SWG_ORIGINAL_LAYOUT(sizeof(SpriteAppearanceTemplate) == 0x44, "SpriteAppearanceTemplate is 0x44 bytes (operator new)");

#endif
