// SkeletalAnimationTemplate.cpp -- see SkeletalAnimationTemplate.h.
#include "SkeletalAnimationTemplate.h"
#include "LessPointerComparator.h"
#include "SkeletalAnimation.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Log.h"

#include <cstdio>
#include <cstring>

namespace SkeletalAnimationTemplateListNamespace
{
    typedef LessPointerComparator LessCrcStringPointer;   // compares the pointees with CrcString::operator< (src/shared/foundation/LessPointerComparator.h)

    typedef std::map<Tag, SkeletalAnimationTemplateList::CreateFunction>                       CreationFunctionMap;
    typedef std::map<const CrcString *, const SkeletalAnimationTemplate *, LessCrcStringPointer> TemplateMap;
    typedef std::map<std::string, void *>                                                        XmlCreationFunctionMap;

    bool                    s_installed = false;
    CreationFunctionMap    *s_creationFunctions = nullptr;
    TemplateMap            *s_namedTemplates = nullptr;
    XmlCreationFunctionMap *s_xmlCreationFunctions = nullptr;

    char s_crashReportInfo[0x208];
}
using namespace SkeletalAnimationTemplateListNamespace;

// ======================================================================================================================
// SkeletalAnimationTemplate
// ======================================================================================================================

void SkeletalAnimationTemplate::install()
{
    s_crashReportInfo[0] = '\0';
    ExitChain::add([] { s_crashReportInfo[0] = '\0'; }, "SkeletalAnimationTemplate");   // unregisters the crash text
}

SkeletalAnimationTemplate::SkeletalAnimationTemplate(const CrcString &name) : m_name(name), m_referenceCount(0)
{
    // formats the crash report line and terminates the buffer
    std::snprintf(s_crashReportInfo, 0x207, "SkeletalAnimationTemplate: %s\n", name.getString());
    s_crashReportInfo[0x207] = '\0';
}

SkeletalAnimationTemplate::~SkeletalAnimationTemplate() {}

bool SkeletalAnimationTemplate::supportsWriting() const { return false; }

void SkeletalAnimationTemplate::write(IffWriter &) const {}

// `xor eax, eax`
const SkeletalAnimationTemplateUiFactory *SkeletalAnimationTemplate::getConstUiFactory() const { return nullptr; }

void SkeletalAnimationTemplate::garbageCollect() const {}

void SkeletalAnimationTemplate::release() const
{
    --m_referenceCount;
    if (m_referenceCount < 1)
    {
        SkeletalAnimationTemplateList::stopTracking(this);
        delete this;
    }
}

// ======================================================================================================================
// SkeletalAnimationTemplateList
// ======================================================================================================================

void SkeletalAnimationTemplateList::install()
{
    if (s_installed)
        throw SkeletalAnimationError("SkeletalAnimationTemplateList already installed");
    s_namedTemplates = new TemplateMap();
    s_creationFunctions = new CreationFunctionMap();
    s_xmlCreationFunctions = new XmlCreationFunctionMap();
    s_installed = true;
    ExitChain::add(SkeletalAnimationTemplateList::remove, "SkeletalAnimationTemplateList");
}

bool SkeletalAnimationTemplateList::isInstalled() { return s_installed; }

// ExitChain: the original silently drops the maps (named templates still present are leaked)
void SkeletalAnimationTemplateList::remove()
{
    if (!s_installed)
        return;
    delete s_namedTemplates;
    s_namedTemplates = nullptr;
    delete s_creationFunctions;
    s_creationFunctions = nullptr;
    delete s_xmlCreationFunctions;
    s_xmlCreationFunctions = nullptr;
    s_installed = false;
}

bool SkeletalAnimationTemplateList::registerCreateFunction(Tag tag, CreateFunction createFunction)
{
    if (!s_installed)
        throw SkeletalAnimationError("SkeletalAnimationTemplateList not installed");
    return s_creationFunctions->insert(CreationFunctionMap::value_type(tag, createFunction)).second;
}

bool SkeletalAnimationTemplateList::deregisterCreateFunction(Tag tag)
{
    if (!s_installed)
        throw SkeletalAnimationError("SkeletalAnimationTemplateList not installed");
    return s_creationFunctions->erase(tag) != 0;
}

bool SkeletalAnimationTemplateList::hasCreateFunction(Tag tag)
{
    return s_installed && s_creationFunctions->find(tag) != s_creationFunctions->end();
}

void SkeletalAnimationTemplateList::registerXmlCreateFunction(const char *elementName, void *createFunction)
{
    if (!s_installed)
        throw SkeletalAnimationError("SkeletalAnimationTemplateList not installed");
    if (!s_xmlCreationFunctions->insert(XmlCreationFunctionMap::value_type(elementName, createFunction)).second)
        throw SkeletalAnimationError(std::string("Failed to insert animation's xml create function for element [") + elementName + "], probably trying to register it more than once.");
}

void SkeletalAnimationTemplateList::deregisterXmlCreateFunction(const char *elementName)
{
    if (!s_installed)
        throw SkeletalAnimationError("SkeletalAnimationTemplateList not installed");
    if (s_xmlCreationFunctions->erase(elementName) == 0)
        throw SkeletalAnimationError(std::string("Failed to deregister animation's xml create function for element [") + elementName + "] --- element not registered.");
}

// Stands in for the original's fetch(XmlTreeNode const&, int): XML animation templates are not implemented.
const SkeletalAnimationTemplate *SkeletalAnimationTemplateList::fetchXml(const char *elementName)
{
    Log::write("UNIMPLEMENTED SkeletalAnimationTemplateList::fetch(XmlTreeNode) (element %s)", elementName ? elementName : "");
    throw SkeletalAnimationError("UNIMPLEMENTED: XML animation templates");
}

const SkeletalAnimationTemplate *SkeletalAnimationTemplateList::fetch(const CrcString &name)
{
    if (!s_installed)
        throw SkeletalAnimationError("SkeletalAnimationTemplateList not installed");

    TemplateMap::const_iterator found = s_namedTemplates->find(&name);
    if (found != s_namedTemplates->end())
    {
        found->second->fetch();
        return found->second;
    }

    // Iff iff(name.getString()) : the file goes through the VFS reader
    Iff iff(SkelIff::readFile(name.getString()));
    const Tag typeTag = iff.getCurrentName();
    CreationFunctionMap::const_iterator creator = s_creationFunctions->find(typeTag);
    if (creator == s_creationFunctions->end())
        throw SkeletalAnimationError("SkeletalAnimationTemplate type [tag=" + SkelIff::describe(typeTag) + "] unknown (" + name.getString() + ")");

    // CrcLowerString(name.getString()) normalises the name; the create function receives it by const reference
    const CrcLowerString lowerName(name.getString());
    SkeletalAnimationTemplate *const newTemplate = (*creator->second)(lowerName, iff);
    if (!newTemplate)
        throw SkeletalAnimationError(std::string("create function returned no template for ") + name.getString());
    newTemplate->fetch();
    s_namedTemplates->insert(TemplateMap::value_type(&newTemplate->getName(), newTemplate));
    return newTemplate;
}

const SkeletalAnimationTemplate *SkeletalAnimationTemplateList::fetch(Iff &iff)
{
    if (!s_installed)
        throw SkeletalAnimationError("SkeletalAnimationTemplateList not installed");

    const Tag typeTag = iff.getCurrentName();
    if (typeTag == TAG(N, A, M, E))
    {
        SkelIff::enterChunk(iff, TAG(N, A, M, E));
        const std::string fileName = SkelIff::readString(iff);
        SkelIff::exitChunk(iff);
        const CrcLowerString lowerName(fileName.c_str());
        return fetch(lowerName);
    }

    CreationFunctionMap::const_iterator creator = s_creationFunctions->find(typeTag);
    if (creator == s_creationFunctions->end())
        throw SkeletalAnimationError("SkeletalAnimationTemplate type [tag=" + SkelIff::describe(typeTag) + "] unknown");
    SkeletalAnimationTemplate *const newTemplate = (*creator->second)(CrcLowerString::getEmpty(), iff);
    if (!newTemplate)
        throw SkeletalAnimationError("create function returned no template");
    newTemplate->fetch();
    return newTemplate;
}

// unnamed templates are not tracked
void SkeletalAnimationTemplateList::stopTracking(const SkeletalAnimationTemplate *skeletalAnimationTemplate)
{
    if (!s_installed || !skeletalAnimationTemplate)
        return;
    const CrcString &name = skeletalAnimationTemplate->getName();
    const char *const text = name.getString();
    if (!text || !*text)
        return;
    TemplateMap::iterator it = s_namedTemplates->find(&name);
    if (it != s_namedTemplates->end())
        s_namedTemplates->erase(it);
}

size_t SkeletalAnimationTemplateList::getNamedTemplateCount() { return s_namedTemplates ? s_namedTemplates->size() : 0; }
