// PlaybackScriptTemplateList.cpp -- see PlaybackScriptTemplateList.h.
#include "PlaybackScriptTemplateList.h"

#include "CrcStrings.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "PlaybackScriptTemplate.h"
#include "TreeFile.h"

#include <map>

namespace
{
    struct CrcStringLess
    {
        bool operator()(const CrcString *a, const CrcString *b) const { return *a < *b; }
    };

    typedef std::map<const CrcString *, PlaybackScriptTemplate *, CrcStringLess> TemplateMap;

    TemplateMap     *s_templates = nullptr;
    bool             s_installed = false;
    const TreeFile  *s_fileSystem = nullptr;
}

void PlaybackScriptTemplateList::install()
{
    s_templates = new TemplateMap();
    s_installed = true;
    ExitChain::add(remove, "PlaybackScriptTemplateList", 0, false);
}

void PlaybackScriptTemplateList::remove()
{
    delete s_templates;
    s_templates = nullptr;
    s_installed = false;
}

bool PlaybackScriptTemplateList::isInstalled() { return s_installed; }

void PlaybackScriptTemplateList::setFileSystem(const TreeFile *fileSystem) { s_fileSystem = fileSystem; }

int PlaybackScriptTemplateList::getTemplateCount()
{
    return s_templates ? static_cast<int>(s_templates->size()) : 0;
}

const PlaybackScriptTemplate *PlaybackScriptTemplateList::fetch(const CrcString &filename)
{
    PlaybackScriptTemplate *scriptTemplate = nullptr;

    TemplateMap::iterator found = s_templates->find(&filename);
    if (found != s_templates->end())
    {
        scriptTemplate = found->second;
    }
    else
    {
        const char *name = filename.getString();
        std::vector<uint8_t> bytes;
        if (!s_fileSystem || !s_fileSystem->exists(name))       // TreeFile::exists
        {
            Warning("specified PlaybackScriptTemplate file [%s] does not exist\n", name);
            return nullptr;
        }
        if (!s_fileSystem->open(name, bytes))
        {
            Warning("specified PlaybackScriptTemplate file [%s] does not exist\n", name);
            return nullptr;
        }
        Iff iff(std::move(bytes));                               // Iff(filename)
        scriptTemplate = new PlaybackScriptTemplate(iff, filename);
        s_templates->insert(std::make_pair(static_cast<const CrcString *>(&scriptTemplate->getName()), scriptTemplate));
    }

    scriptTemplate->fetch();
    return scriptTemplate;
}

PlaybackScript *PlaybackScriptTemplateList::createPlaybackScript(const CrcString &templateName, int priority, const ObjectVector &actors)
{
    const PlaybackScriptTemplate *scriptTemplate = fetch(templateName);
    if (!scriptTemplate)
        return nullptr;
    PlaybackScript *script = scriptTemplate->createPlaybackScript(priority, actors);
    scriptTemplate->release();
    return script;
}

// erase the entry whose key compares equal to the template's name
void PlaybackScriptTemplateList::stopTracking(const PlaybackScriptTemplate *playbackScriptTemplate)
{
    if (!s_templates)
        return;
    const CrcString *key = &playbackScriptTemplate->getName();
    TemplateMap::iterator found = s_templates->find(key);
    if (found != s_templates->end())
        s_templates->erase(found);
}
