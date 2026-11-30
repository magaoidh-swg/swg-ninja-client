// BlueprintTextureRenderer.h -- the per-use texture renderer of a .trt blueprint: tracks the customization values of one CustomizationData and hands out the
// matching shared baked texture.
//
#ifndef SWG_CLIENT_BLUEPRINTTEXTURERENDERER_BLUEPRINTTEXTURERENDERER_H
#define SWG_CLIENT_BLUEPRINTTEXTURERENDERER_BLUEPRINTTEXTURERENDERER_H

#include "TextureRenderer.h"

#include <string>
#include <vector>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class BlueprintSharedTextureRenderer;
class BlueprintTextureRendererTemplate;
class CustomizationData;
class Texture;

class BlueprintTextureRenderer : public TextureRenderer
{
    friend class BlueprintTextureRendererTemplate;

public:
    virtual bool           render();
    virtual void           setCustomizationData(CustomizationData *customizationData);
    virtual void           addCustomizationVariables(CustomizationData &customizationData) const;
    virtual const Texture *fetchTexture() const;
    virtual bool           isTextureReady() const;

    // reconstruction helpers (tests)
    const std::vector<int> &getIntValues() const { return *m_intValues; }
    bool                    isModified() const { return m_isModified; }
    const BlueprintSharedTextureRenderer *getSharedTextureRenderer() const { return m_sharedTextureRenderer; }
    const BlueprintSharedTextureRenderer *getPreviousSharedTextureRenderer() const { return m_previousSharedTextureRenderer; }
    const CustomizationData *getCustomizationData() const { return m_customizationData; }

    static const std::string &getPrivateVariableNamePrefix();     // "/private/"
    static const std::string &getSharedVariableNamePrefix();      // "/shared_owner/"

private:
    typedef std::vector<int> IntVector;

    static void handleCustomizationModificationCallback(const CustomizationData &customizationData, const void *context);

    explicit BlueprintTextureRenderer(const BlueprintTextureRendererTemplate &blueprintTextureRendererTemplate);
    virtual ~BlueprintTextureRenderer();

    const BlueprintTextureRendererTemplate &getBlueprintTextureRendererTemplate() const;
    void handleCustomizationModification(const CustomizationData &customizationData);

    BlueprintTextureRenderer();
    BlueprintTextureRenderer(const BlueprintTextureRenderer &);
    BlueprintTextureRenderer &operator=(const BlueprintTextureRenderer &);

    CustomizationData                            *m_customizationData;            // +0xc
    IntVector *const                              m_intValues;                    // +0x10
    mutable bool                                  m_isModified;                   // +0x14
    mutable const BlueprintSharedTextureRenderer *m_sharedTextureRenderer;        // +0x18
    mutable const BlueprintSharedTextureRenderer *m_previousSharedTextureRenderer;// +0x1c
};

SWG_ORIGINAL_LAYOUT(sizeof(BlueprintTextureRenderer) == 0x20, "BlueprintTextureRenderer is 0x20 bytes (operator new 0x20)");

#endif
