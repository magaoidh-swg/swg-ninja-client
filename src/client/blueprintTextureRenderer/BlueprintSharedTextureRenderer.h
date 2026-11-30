// BlueprintSharedTextureRenderer.h -- one baked configuration (one set of customization values) of a BlueprintTextureRendererTemplate, shared by every
// BlueprintTextureRenderer that asks for the same values.
//
#ifndef SWG_CLIENT_BLUEPRINTTEXTURERENDERER_BLUEPRINTSHAREDTEXTURERENDERER_H
#define SWG_CLIENT_BLUEPRINTTEXTURERENDERER_BLUEPRINTSHAREDTEXTURERENDERER_H

#include "TextureRenderer.h"

#include <vector>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class BlueprintTextureRendererTemplate;
class CustomizationData;
class Shader;
class Texture;

class BlueprintSharedTextureRenderer : public TextureRenderer
{
public:
    typedef std::vector<int> IntVector;

    BlueprintSharedTextureRenderer(const BlueprintTextureRendererTemplate &textureRendererTemplate, const IntVector &intValues);

    virtual bool           render();
    virtual void           setCustomizationData(CustomizationData *customizationData);
    virtual void           addCustomizationVariables(CustomizationData &customizationData) const;
    virtual const Texture *fetchTexture() const;
    virtual bool           isTextureReady() const;

    const IntVector       &getIntValues() const { return *m_intValues; }                             // inline
    bool                   isBakingComplete() const { return m_isBakingComplete; }                  // inline (+0x18)

    // reconstruction helpers (tests)
    const std::vector<Shader *> &getShaders() const { return *m_shaders; }

private:
    typedef std::vector<Shader *> ShaderVector;

    virtual ~BlueprintSharedTextureRenderer();

    BlueprintSharedTextureRenderer();
    BlueprintSharedTextureRenderer(const BlueprintSharedTextureRenderer &);
    BlueprintSharedTextureRenderer &operator=(const BlueprintSharedTextureRenderer &);

    IntVector    *const m_intValues;         // +0xc
    Texture      *const m_texture;           // +0x10
    ShaderVector *const m_shaders;           // +0x14
    bool                m_isBakingComplete;  // +0x18
};

SWG_ORIGINAL_LAYOUT(sizeof(BlueprintSharedTextureRenderer) == 0x1c, "BlueprintSharedTextureRenderer is 0x1c bytes (operator new 0x1c)");

#endif
