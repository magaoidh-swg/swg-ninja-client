// LogicalAnimationTableTemplateList.cpp -- see LogicalAnimationTableTemplateList.h.
#include "LogicalAnimationTableTemplateList.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "LogicalAnimationTableTemplate.h"
#include "StateGraphCommon.h"

#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace LogicalAnimationTableTemplateListNamespace
{
    struct LessCrcStringPointer
    {
        bool operator()(const CrcString *lhs, const CrcString *rhs) const { return *lhs < *rhs; }
    };
    typedef std::map<const CrcString *, LogicalAnimationTableTemplate *, LessCrcStringPointer> TemplateMap;

    bool         s_installed = false;
    bool         s_disableLatXmlSupport = false;
    TemplateMap *s_templates = nullptr;

    bool nameEndsInXml(const char *name)
    {
        if (!name)
            return false;
        const size_t length = std::strlen(name);
        return length >= 4 && name[length - 4] == '.' && name[length - 3] == 'x' && name[length - 2] == 'm' && name[length - 1] == 'l';
    }

    LogicalAnimationTableTemplate *fetchCachedTemplate(const CrcString &pathName)
    {
        const TemplateMap::iterator it = s_templates->find(&pathName);
        if (it == s_templates->end())
            return nullptr;
        LogicalAnimationTableTemplate *const latTemplate = it->second;
        if (!latTemplate)
            StateGraph::dataFatal("LAT List: pathName [%s] is cached but maps to a NULL LAT.", pathName.getString());
        latTemplate->fetch();
        return latTemplate;
    }

    LogicalAnimationTableTemplate *createTemplateFromIffFileName(const CrcString &pathName)
    {
        if (!pathName.getString())
            return nullptr;
        Iff iff(SkelIff::readFile(pathName.getString()));
        LogicalAnimationTableTemplate *const latTemplate = LogicalAnimationTableTemplate::create(pathName, iff);
        if (!latTemplate)
            WarningStrictFatal("LogicalAnimationTableTemplate create function for [%s] returned null.", pathName.getString());
        return latTemplate;
    }

    // XML .lat files are a tool format (libxml) outside this library; returns nothing unless such a file exists, in which case it is UNIMPLEMENTED
    LogicalAnimationTableTemplate *createTemplateFromXmlFileName(const CrcString &pathName)
    {
        if (s_disableLatXmlSupport)
            return nullptr;
        const char *const cPathName = pathName.getString();
        if (!cPathName)
            return nullptr;
        const SkelIff::FileReader reader = SkelIff::getFileReader();
        std::vector<uint8_t> bytes;
        if (!reader || !reader(cPathName, bytes))
            return nullptr;
        StateGraph::unimplemented((std::string("LogicalAnimationTableTemplate XML constructor for ") + cPathName).c_str());
    }
}
using namespace LogicalAnimationTableTemplateListNamespace;

void LogicalAnimationTableTemplateList::install()
{
    s_templates = new TemplateMap();
    s_installed = true;
    ExitChain::add(LogicalAnimationTableTemplateList::remove, "LogicalAnimationTableTemplateList");
}

bool LogicalAnimationTableTemplateList::isInstalled() { return s_installed; }

void LogicalAnimationTableTemplateList::remove()
{
    s_installed = false;
    delete s_templates;
    s_templates = nullptr;
}

const LogicalAnimationTableTemplate *LogicalAnimationTableTemplateList::fetch(const CrcString &pathName)
{
    if (!s_installed)
        StateGraph::dataFatal("LogicalAnimationTableTemplateList not installed");

    LogicalAnimationTableTemplate *latTemplate = fetchCachedTemplate(pathName);
    if (latTemplate)
        return latTemplate;

    const bool requestedFileNameIsXml = nameEndsInXml(pathName.getString());
    std::string xmlFileName(pathName.getString());
    if (!requestedFileNameIsXml)
        xmlFileName.append(".xml");
    const TemporaryCrcString crcXmlFileName(xmlFileName.c_str(), false);

    if (!requestedFileNameIsXml)
    {
        latTemplate = fetchCachedTemplate(crcXmlFileName);
        if (latTemplate)
            return latTemplate;
    }

    latTemplate = createTemplateFromXmlFileName(crcXmlFileName);
    if (requestedFileNameIsXml)
    {
        if (!latTemplate)
            StateGraph::dataFatal("LogicalAnimationTableTemplateList::fetch(): caller tried to open XML LAT file [%s] but we got back a NULL template, file probably doesn't exist.", xmlFileName.c_str());
    }
    else if (!latTemplate)
    {
        latTemplate = createTemplateFromIffFileName(pathName);
        if (!latTemplate)
            return nullptr;
    }

    s_templates->insert(TemplateMap::value_type(&latTemplate->getName(), latTemplate));
    latTemplate->fetch();
    return latTemplate;
}

void LogicalAnimationTableTemplateList::stopTracking(const LogicalAnimationTableTemplate &latTemplate)
{
    if (!s_templates)
        return;
    const CrcString &templateName = latTemplate.getName();
    if (*templateName.getString() == '\0')
        return;
    const TemplateMap::iterator it = s_templates->find(&templateName);
    if (it != s_templates->end())
        s_templates->erase(it);
}

// LogicalAnimationTableTemplate::garbageCollect of every cached table
void LogicalAnimationTableTemplateList::garbageCollect()
{
    if (!s_templates)
        return;
    for (TemplateMap::const_iterator it = s_templates->begin(); it != s_templates->end(); ++it)
        if (it->second)
            it->second->garbageCollect();
}

size_t LogicalAnimationTableTemplateList::getTemplateCount() { return s_templates ? s_templates->size() : 0; }
