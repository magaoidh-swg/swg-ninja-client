// TextureRenderer.h -- abstract per-use texture baker: draws its template's data into a texture (BlueprintTextureRenderer is the one concrete class).
//
#ifndef SWG_CLIENT_TEXTURERENDERER_TEXTURERENDERER_H
#define SWG_CLIENT_TEXTURERENDERER_TEXTURERENDERER_H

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

#if defined(_M_IX86) || defined(__i386__)
static_assert(sizeof(TextureRenderer) == 0xc, "TextureRenderer is 0xc bytes");
#endif

#endif
