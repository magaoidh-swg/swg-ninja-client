// TextureRendererTemplate.cpp -- see TextureRendererTemplate.h.
#include "TextureRendererTemplate.h"

#include "CrcStrings.h"
#include "Fatal.h"
#include "TextureRendererList.h"
#include "clientGraphics/TextureList.h"

// refcount 0, name = new CrcLowerString(name), width / height 0, empty format vector
TextureRendererTemplate::TextureRendererTemplate(const char *name)
    : m_referenceCount(0), m_crcName(new CrcLowerString(name)), m_destinationPreferredWidth(0), m_destinationPreferredHeight(0), m_runtimeFormats(new std::vector<TextureFormat>())
{
}

TextureRendererTemplate::~TextureRendererTemplate()
{
    delete m_runtimeFormats;
    delete m_crcName;
}

// the last release unregisters the template from the TextureRendererList and deletes it
void TextureRendererTemplate::release() const
{
    --m_referenceCount;
    if (m_referenceCount == 0)
    {
        TextureRendererList::removeFromList(this);
        delete this;
    }
}

int TextureRendererTemplate::getDestinationRuntimeFormatCount() const
{
    return static_cast<int>(m_runtimeFormats->size());
}

TextureFormat TextureRendererTemplate::getDestinationRuntimeFormat(int index) const
{
    return (*m_runtimeFormats)[static_cast<size_t>(index)];
}

// the retail code ignores its arguments and appends the single format TF_ARGB_8888 (value 0)
void TextureRendererTemplate::setDestinationRuntimeFormats(const TextureFormat *, int)
{
    m_runtimeFormats->push_back(TF_ARGB_8888);
}

// TextureList::fetch(renderTarget false, cubeMap false, preferred width, preferred height, 1 mip level, runtime formats)
Texture *TextureRendererTemplate::fetchCompatibleTexture() const
{
    const int runtimeFormatCount = getDestinationRuntimeFormatCount();
    return TextureList::fetch(false, false, m_destinationPreferredWidth, m_destinationPreferredHeight, 1,
                              runtimeFormatCount ? &(*m_runtimeFormats)[0] : nullptr, runtimeFormatCount);
}
