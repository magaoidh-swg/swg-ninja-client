// BeamAppearanceTemplate.h -- the 'BEAM' appearance template: length, width, colour and the shader of a BeamAppearance.
//
#ifndef SWG_CLIENT_OBJECTSPECIAL_BEAMAPPEARANCETEMPLATE_H
#define SWG_CLIENT_OBJECTSPECIAL_BEAMAPPEARANCETEMPLATE_H

#include "AppearanceTemplate.h"
#include "Colors.h"
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Iff;
class ShaderTemplate;

class BeamAppearanceTemplate : public AppearanceTemplate
{
public:
    static void install();
    static void remove();
    static AppearanceTemplate *create(const char *fileName, Iff *iff);

    BeamAppearanceTemplate(const char *fileName, Iff *iff);
    virtual ~BeamAppearanceTemplate();

    virtual Appearance *createAppearance() const;

    float getLength() const { return m_length; }
    float getWidth() const { return m_width; }
    const VectorArgb &getColor() const { return m_color; }
    const ShaderTemplate *getShaderTemplate() const { return m_shaderTemplate; }

private:
    BeamAppearanceTemplate();
    BeamAppearanceTemplate(const BeamAppearanceTemplate &);
    BeamAppearanceTemplate &operator=(const BeamAppearanceTemplate &);

    void load(Iff *iff);
    void load_0000(Iff *iff);

    float                 m_length;          // +0x20
    float                 m_width;           // +0x24
    VectorArgb            m_color;           // +0x28
    const ShaderTemplate *m_shaderTemplate;  // +0x38
};

SWG_ORIGINAL_LAYOUT(sizeof(BeamAppearanceTemplate) == 0x3c, "BeamAppearanceTemplate is 0x3c bytes (operator new)");

#endif
