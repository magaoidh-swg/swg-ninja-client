// TextureRendererTemplate.h -- shared description of a texture renderer (name, destination texture size / formats) from which TextureRenderers are made.
//
#ifndef SWG_CLIENT_TEXTURERENDERER_TEXTURERENDERERTEMPLATE_H
#define SWG_CLIENT_TEXTURERENDERER_TEXTURERENDERERTEMPLATE_H

#include "clientGraphics/TextureFormat.h"

#include <cstddef>
#include <string>
#include <vector>

class CrcLowerString;
class CustomizationData;
class CustomizationVariable;
class Texture;
class TextureRenderer;

class TextureRendererTemplate
{
public:
    virtual ~TextureRendererTemplate();

    virtual TextureRenderer        *createTextureRenderer() const = 0;                                    // slot 1
    virtual void                    addCustomizationVariables(CustomizationData &customizationData) const = 0;   // slot 2
    virtual int                     getCustomizationVariableCount() const = 0;                            // slot 3
    virtual const std::string      &getCustomizationVariableName(int index) const = 0;                    // slot 4
    virtual bool                    isCustomizationVariablePrivate(int index) const = 0;                  // slot 5
    virtual CustomizationVariable  *createCustomizationVariable(int index) const = 0;                     // slot 6

    const CrcLowerString           &getCrcName() const { return *m_crcName; }
    int                             getReferenceCount() const { return m_referenceCount; }

    int                             getDestinationPreferredWidth() const { return m_destinationPreferredWidth; }
    int                             getDestinationPreferredHeight() const { return m_destinationPreferredHeight; }
    int                             getDestinationRuntimeFormatCount() const;
    TextureFormat                   getDestinationRuntimeFormat(int index) const;

    void                            fetch() const { ++m_referenceCount; }
    void                            release() const;

    Texture                        *fetchCompatibleTexture() const;

protected:
    explicit TextureRendererTemplate(const char *name);

    void setDestinationPreferredWidth(int width) { m_destinationPreferredWidth = width; }
    void setDestinationPreferredHeight(int height) { m_destinationPreferredHeight = height; }
    void setDestinationRuntimeFormats(const TextureFormat *runtimeFormats, int runtimeFormatCount);

private:
    TextureRendererTemplate();
    TextureRendererTemplate(const TextureRendererTemplate &);
    TextureRendererTemplate &operator=(const TextureRendererTemplate &);

    mutable int                    m_referenceCount;              // +4
    CrcLowerString                *m_crcName;                     // +8
    int                            m_destinationPreferredWidth;   // +0xc
    int                            m_destinationPreferredHeight;  // +0x10
    std::vector<TextureFormat>    *m_runtimeFormats;              // +0x14
};

#if defined(_M_IX86) || defined(__i386__)
static_assert(sizeof(TextureRendererTemplate) == 0x18, "TextureRendererTemplate is 0x18 bytes");
#endif

#endif
