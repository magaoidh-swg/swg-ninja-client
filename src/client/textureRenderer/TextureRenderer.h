// TextureRenderer.h -- abstract per-use texture baker: draws its template's data into a texture (BlueprintTextureRenderer is the one concrete class).
//
#ifndef SWG_CLIENT_TEXTURERENDERER_TEXTURERENDERER_H
#define SWG_CLIENT_TEXTURERENDERER_TEXTURERENDERER_H
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class CustomizationData;
class Texture;
class TextureRendererTemplate;

class TextureRenderer
{
public:
    virtual bool render() = 0;                                                                     // slot 0
    virtual void setCustomizationData(CustomizationData *customizationData) = 0;                  // slot 1
    virtual void addCustomizationVariables(CustomizationData &customizationData) const = 0;       // slot 2
    virtual const Texture *fetchTexture() const = 0;                                               // slot 3
    virtual bool isTextureReady() const = 0;                                                       // slot 4

    void fetch() const { ++m_referenceCount; }
    void release() const;
    int  getReferenceCount() const { return m_referenceCount; }

    const TextureRendererTemplate &getTextureRendererTemplate() const { return m_textureRendererTemplate; }

protected:
    explicit TextureRenderer(const TextureRendererTemplate &textureRendererTemplate);
    virtual ~TextureRenderer();

    void signalModified();                                                                         // TextureRendererManager::submitTextureRenderer(this)

private:
    TextureRenderer();
    TextureRenderer(const TextureRenderer &);
    TextureRenderer &operator=(const TextureRenderer &);

    const TextureRendererTemplate &m_textureRendererTemplate;   // +4
    mutable int                    m_referenceCount;            // +8
};

SWG_ORIGINAL_LAYOUT(sizeof(TextureRenderer) == 0xc, "TextureRenderer is 0xc bytes");

#endif
