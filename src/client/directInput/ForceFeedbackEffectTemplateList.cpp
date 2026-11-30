// ForceFeedbackEffectTemplateList.cpp -- see ForceFeedbackEffectTemplateList.h.
#include "ForceFeedbackEffectTemplateList.h"

#include "ConfigClientDirectInput.h"
#include "Crc.h"
#include "ExitChain.h"
#include "ForceFeedbackEffectTemplate.h"

#include <cstring>
#include <map>

namespace
{
    typedef std::map<uint32_t, ForceFeedbackEffectTemplate *> TemplateMap;
    TemplateMap *s_map = nullptr;
    bool s_installed = false;
    char s_pathBuffer[512];
    ForceFeedbackEffectTemplateList::PathNameFunction s_pathName;  // TreeFile::getPathName
}

void ForceFeedbackEffectTemplateList::setPathNameFunction(const PathNameFunction &f) { s_pathName = f; }
bool ForceFeedbackEffectTemplateList::isInstalled() { return s_installed; }

void ForceFeedbackEffectTemplateList::install()
{
    s_installed = true;
    s_map = new TemplateMap;
    ExitChain::add(&ForceFeedbackEffectTemplateList::remove, "ForceFeedbackEffectTemplateList", 0, false);
}

void ForceFeedbackEffectTemplateList::remove()
{
    ForceFeedbackEffectTemplate::deleteAllQueuedDeletes(true);
    delete s_map;
    s_map = nullptr;
    s_installed = false;
}

const ForceFeedbackEffectTemplate *ForceFeedbackEffectTemplateList::fetch(const std::string &fileName, bool fireAndForget)
{
    if (!ConfigClientDirectInput::getEnableForceFeedback())
        return nullptr;
    if (!s_pathName || !s_pathName(fileName.c_str(), s_pathBuffer, static_cast<int>(sizeof(s_pathBuffer))))
    {
        s_pathBuffer[0] = 0;
        return nullptr;
    }
    const uint32_t crc = Crc::calculate(s_pathBuffer);
    TemplateMap::const_iterator it = s_map->find(crc);
    if (it != s_map->end())
        return fetch(it->second);
    ForceFeedbackEffectTemplate *t = new ForceFeedbackEffectTemplate(std::string(s_pathBuffer), fireAndForget);
    addNamedForceFeedbackEffectTemplate(t);
    return fetch(t);
}

const ForceFeedbackEffectTemplate *ForceFeedbackEffectTemplateList::fetch(const ForceFeedbackEffectTemplate *effectTemplate)
{
    if (!ConfigClientDirectInput::getEnableForceFeedback())
        return nullptr;
    if (effectTemplate)
        effectTemplate->fetch();
    return effectTemplate;
}

void ForceFeedbackEffectTemplateList::release(const ForceFeedbackEffectTemplate *effectTemplate)
{
    if (effectTemplate)
        effectTemplate->release();
}

// std::map::insert -- an existing crc keeps its first template
void ForceFeedbackEffectTemplateList::addNamedForceFeedbackEffectTemplate(ForceFeedbackEffectTemplate *effectTemplate)
{
    s_map->insert(TemplateMap::value_type(effectTemplate->getCrc(), effectTemplate));
}

// erase by crc, true when exactly one entry was removed
bool ForceFeedbackEffectTemplateList::removeForceFeedbackEffectTemplate(ForceFeedbackEffectTemplate *effectTemplate)
{
    return s_map->erase(effectTemplate->getCrc()) == 1;
}
