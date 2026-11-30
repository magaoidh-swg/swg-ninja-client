// AnimationStateHierarchyTemplateList.cpp -- see AnimationStateHierarchyTemplateList.h.
#include "AnimationStateHierarchyTemplateList.h"
#include "AnimationStateHierarchyTemplate.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "StateGraphCommon.h"

#include <cstring>
#include <map>
#include <string>

namespace AnimationStateHierarchyTemplateListNamespace
{
    struct LessCrcStringPointer
    {
        bool operator()(const CrcString *lhs, const CrcString *rhs) const { return *lhs < *rhs; }   // compares with CrcString::operator<
    };
    typedef std::map<const CrcString *, AnimationStateHierarchyTemplate *, LessCrcStringPointer> TemplateMap;

    bool                                                           s_installed = false;
    bool                                                           s_disableAshXmlSupport = false;
    TemplateMap                                                   *s_templates = nullptr;
    AnimationStateHierarchyTemplateList::XmlCreateFunction         s_xmlCreateFunction = nullptr;
    AnimationStateHierarchyTemplateList::CreateFunction            s_createFunction = nullptr;

    bool nameEndsInXml(const char *name)
    {
        if (!name)
            return false;
        const size_t length = std::strlen(name);
        return length >= 4 && name[length - 4] == '.' && name[length - 3] == 'x' && name[length - 2] == 'm' && name[length - 1] == 'l';
    }

    // TreeFile::exists is the installed file reader here
    bool fileExists(const char *path, std::vector<uint8_t> &bytes)
    {
        const SkelIff::FileReader reader = SkelIff::getFileReader();
        return reader && reader(path, bytes);
    }

    AnimationStateHierarchyTemplate *createTemplateFromXmlFileName(const CrcString &pathName)
    {
        if (!s_xmlCreateFunction)
            Fatal("AnimationStateHierarchyTemplateList requires an XML create function but none was provided.");
        if (s_disableAshXmlSupport)
            return nullptr;
        const char *const cPathName = pathName.getString();
        if (!cPathName)
            return nullptr;
        std::vector<uint8_t> bytes;
        if (!fileExists(cPathName, bytes))
            return nullptr;
        return (*s_xmlCreateFunction)(pathName, bytes);
    }

    AnimationStateHierarchyTemplate *createTemplateFromIffFileName(const CrcString &pathName)
    {
        if (!pathName.getString())
            return nullptr;
        if (!s_createFunction)
            StateGraph::dataFatal("AnimationStateHierarchyTemplateList create function not installed");
        Iff iff(SkelIff::readFile(pathName.getString()));
        AnimationStateHierarchyTemplate *const ashTemplate = (*s_createFunction)(pathName, iff);
        if (!ashTemplate)
            WarningStrictFatal("AnimationStateHierarchyTemplate create function for [%s] returned null.", pathName.getString());
        return ashTemplate;
    }

    AnimationStateHierarchyTemplate *fetchCachedTemplate(const CrcString &pathName)
    {
        const TemplateMap::iterator it = s_templates->find(&pathName);
        if (it == s_templates->end())
            return nullptr;
        AnimationStateHierarchyTemplate *const ashTemplate = it->second;
        if (!ashTemplate)
            StateGraph::dataFatal("ASH List: pathName [%s] is cached but maps to a NULL ASH.", pathName.getString());
        ashTemplate->fetch();
        return ashTemplate;
    }
}
using namespace AnimationStateHierarchyTemplateListNamespace;

void AnimationStateHierarchyTemplateList::install()
{
    s_templates = new TemplateMap();
    s_installed = true;
    ExitChain::add(AnimationStateHierarchyTemplateList::remove, "AnimationStateHierarchyTemplateList");
}

bool AnimationStateHierarchyTemplateList::isInstalled() { return s_installed; }

// the original ExitChain callback frees the map (the templates themselves are owned by their users)
void AnimationStateHierarchyTemplateList::remove()
{
    s_installed = false;
    delete s_templates;
    s_templates = nullptr;
    s_createFunction = nullptr;
    s_xmlCreateFunction = nullptr;
}

void AnimationStateHierarchyTemplateList::setCreateFunction(CreateFunction createFunction) { s_createFunction = createFunction; }

void AnimationStateHierarchyTemplateList::setXmlCreateFunction(XmlCreateFunction xmlCreateFunction) { s_xmlCreateFunction = xmlCreateFunction; }

const AnimationStateHierarchyTemplate *AnimationStateHierarchyTemplateList::fetch(const CrcString &pathName)
{
    if (!s_installed)
        StateGraph::dataFatal("AnimationStateHierarchyTemplateList not installed");

    AnimationStateHierarchyTemplate *ashTemplate = fetchCachedTemplate(pathName);
    if (ashTemplate)
        return ashTemplate;

    const bool requestedFileNameIsXml = nameEndsInXml(pathName.getString());
    std::string xmlFileName(pathName.getString());
    if (!requestedFileNameIsXml)
        xmlFileName.append(".xml");
    const TemporaryCrcString crcXmlFileName(xmlFileName.c_str(), false);

    if (!requestedFileNameIsXml)
    {
        ashTemplate = fetchCachedTemplate(crcXmlFileName);
        if (ashTemplate)
            return ashTemplate;
    }

    ashTemplate = createTemplateFromXmlFileName(crcXmlFileName);
    if (requestedFileNameIsXml)
    {
        if (!ashTemplate)
            StateGraph::dataFatal("AnimationStateHierarchyTemplateList::fetch(): caller tried to open XML ASH file [%s] but we got back a NULL template, file probably doesn't exist.", xmlFileName.c_str());
    }
    else if (!ashTemplate)
    {
        ashTemplate = createTemplateFromIffFileName(pathName);
    }

    if (ashTemplate)
    {
        s_templates->insert(TemplateMap::value_type(&ashTemplate->getName(), ashTemplate));
        ashTemplate->fetch();
    }
    return ashTemplate;
}

void AnimationStateHierarchyTemplateList::stopTracking(const AnimationStateHierarchyTemplate &ashTemplate)
{
    if (!s_templates)
        return;
    const CrcString &templateName = ashTemplate.getName();
    if (*templateName.getString() == '\0')
        return;
    const TemplateMap::iterator it = s_templates->find(&templateName);
    if (it != s_templates->end())
        s_templates->erase(it);
}

size_t AnimationStateHierarchyTemplateList::getTemplateCount() { return s_templates ? s_templates->size() : 0; }
