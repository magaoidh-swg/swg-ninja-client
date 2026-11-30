// TextureRendererList.cpp -- see TextureRendererList.h.
#include "TextureRendererList.h"

#include "CrcStrings.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "ShaderHost.h"
#include "TextureRendererTemplate.h"

#include <map>
#include <vector>

namespace
{
    struct KeyLess { bool operator()(const CrcString *a, const CrcString *b) const { return *a < *b; } };    // CrcString::operator<

    typedef std::map<const CrcString *, TextureRendererTemplate *, KeyLess> NamedContainer;
    typedef std::map<Tag, TextureRendererList::TemplateLoader>              LoaderContainer;

    NamedContainer  *ms_textureRendererTemplates = nullptr;
    LoaderContainer *ms_templateLoaders = nullptr;

    std::string tagText(Tag tag)
    {
        char b[5] = { static_cast<char>(tag >> 24), static_cast<char>(tag >> 16), static_cast<char>(tag >> 8), static_cast<char>(tag), 0 };
        return b;
    }
}

bool TextureRendererList::ms_installed = false;

// the retail code registers the ExitChain function first, then allocates the two (empty) maps
void TextureRendererList::install()
{
    ExitChain::add(remove, "TextureRendererList");
    ms_textureRendererTemplates = new NamedContainer();
    ms_templateLoaders = new LoaderContainer();
    ms_installed = true;
}

// deletes the loader map and the named map; the templates still in the named map are NOT released (the retail code leaks them silently)
void TextureRendererList::remove()
{
    delete ms_templateLoaders;
    ms_templateLoaders = nullptr;
    delete ms_textureRendererTemplates;
    ms_textureRendererTemplates = nullptr;
    ms_installed = false;
}

// std::map::insert -- the first loader registered for a tag stays
void TextureRendererList::registerTemplateLoader(Tag templateIdTag, TemplateLoader templateLoader)
{
    ms_templateLoaders->insert(LoaderContainer::value_type(templateIdTag, templateLoader));
}

void TextureRendererList::deregisterTemplateLoader(Tag templateIdTag)
{
    LoaderContainer::iterator i = ms_templateLoaders->find(templateIdTag);
    if (i != ms_templateLoaders->end())
        ms_templateLoaders->erase(i);
}

const TextureRendererTemplate *TextureRendererList::fetch(const CrcString &crcString)
{
    NamedContainer::iterator nameIt = ms_textureRendererTemplates->find(&crcString);
    if (nameIt == ms_textureRendererTemplates->end())
    {
        //-- not loaded yet: the file must exist
        if (!ShaderHost::services().fileExists(crcString.getString()))
        {
            Warning("failed to load TextureRendererTemplate [%s]", crcString.getString());
            return nullptr;
        }

        std::vector<uint8_t> bytes;
        if (!ShaderHost::services().loadFile(crcString.getString(), bytes))
        {
            Warning("failed to load TextureRendererTemplate [%s]", crcString.getString());
            return nullptr;
        }
        Iff iff(bytes);

        //-- the loader is chosen by the tag of the file's top-level form
        const Tag tag = iff.getCurrentName();
        LoaderContainer::iterator loaderIt = ms_templateLoaders->find(tag);
        if (loaderIt == ms_templateLoaders->end())
            Fatal("TextureRendererList::fetch [%s]: unknown texture renderer template loader for [%s]", crcString.getString(), tagText(tag).c_str());

        TextureRendererTemplate *const newTextureRendererTemplate = (*loaderIt->second)(&iff, crcString.getString());

        //-- keyed by the template's own CrcLowerString
        nameIt = ms_textureRendererTemplates->insert(NamedContainer::value_type(&newTextureRendererTemplate->getCrcName(), newTextureRendererTemplate)).first;
    }

    TextureRendererTemplate *const textureRendererTemplate = nameIt->second;
    textureRendererTemplate->fetch();
    return textureRendererTemplate;
}

const TextureRendererTemplate *TextureRendererList::fetch(const char *filename)
{
    const CrcLowerString crcString(filename);
    return fetch(crcString);
}

// an unnamed template made from an already open Iff; it is not entered in the named map
const TextureRendererTemplate *TextureRendererList::fetch(Iff *iff)
{
    const Tag tag = iff->getCurrentName();
    LoaderContainer::iterator loaderIt = ms_templateLoaders->find(tag);
    if (loaderIt == ms_templateLoaders->end())
        Fatal("TextureRendererList::fetch(Iff): unknown texture renderer template loader for [%s]", tagText(tag).c_str());

    TextureRendererTemplate *const textureRendererTemplate = (*loaderIt->second)(iff, "");
    textureRendererTemplate->fetch();
    return textureRendererTemplate;
}

// keyed by the template's CrcLowerString
void TextureRendererList::removeFromList(const TextureRendererTemplate *textureRendererTemplate)
{
    NamedContainer::iterator i = ms_textureRendererTemplates->find(&textureRendererTemplate->getCrcName());
    if (i != ms_textureRendererTemplates->end())
        ms_textureRendererTemplates->erase(i);
}

size_t TextureRendererList::getNamedTemplateCount() { return ms_textureRendererTemplates ? ms_textureRendererTemplates->size() : 0; }
size_t TextureRendererList::getLoaderCount() { return ms_templateLoaders ? ms_templateLoaders->size() : 0; }
