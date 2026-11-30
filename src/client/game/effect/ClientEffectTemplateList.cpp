// ClientEffectTemplateList.cpp -- see ClientEffectTemplateList.h.
#include "ClientEffectTemplateList.h"

#include "ClientEffect.h"
#include "ClientEffectTemplate.h"
#include "CrcStrings.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "TreeFile.h"

#include <map>
#include <vector>

namespace
{
    struct CrcStringLess
    {
        bool operator()(const CrcString *a, const CrcString *b) const { return *a < *b; }
    };

    typedef std::map<const CrcString *, ClientEffectTemplate *, CrcStringLess> TemplateMap;

    TemplateMap *s_templates = nullptr;
    bool s_installed = false;
    const TreeFile *s_fileSystem = nullptr;
}

void ClientEffectTemplateList::install()
{
    s_installed = true;
    s_templates = new TemplateMap();
    ExitChain::add(remove, "ClientEffectTemplateList::remove", 0, false);
}

void ClientEffectTemplateList::remove()
{
    delete s_templates;
    s_templates = nullptr;
    s_installed = false;
}

bool ClientEffectTemplateList::isInstalled() { return s_installed; }

void ClientEffectTemplateList::setFileSystem(const TreeFile *fileSystem) { s_fileSystem = fileSystem; }

int ClientEffectTemplateList::getTemplateCount() { return s_templates ? static_cast<int>(s_templates->size()) : 0; }

const ClientEffectTemplate *ClientEffectTemplateList::fetch(const CrcString &filename)
{
    if (filename == CrcLowerString::getEmpty())
    {
        Warning("ClientEffectTemplateList::fetch called with empty filename");
        return nullptr;
    }

    ClientEffectTemplate *clientEffectTemplate = nullptr;

    TemplateMap::iterator found = s_templates->find(&filename);
    if (found != s_templates->end())
    {
        clientEffectTemplate = found->second;
    }
    else
    {
        const char *name = filename.getString();
        std::vector<uint8_t> bytes;
        if (!s_fileSystem || !s_fileSystem->exists(name))          // TreeFile::exists
        {
            Warning("specified ClientEffectTemplate file [%s] does not exist", name);
            return nullptr;
        }
        if (!s_fileSystem->open(name, bytes))
        {
            Warning("specified ClientEffectTemplate file [%s] does not exist", name);
            return nullptr;
        }
        Iff iff(std::move(bytes));                                  // Iff(filename, optional = false)
        clientEffectTemplate = new ClientEffectTemplate(iff, filename);
        s_templates->insert(std::make_pair(static_cast<const CrcString *>(&clientEffectTemplate->getCrcName()), clientEffectTemplate));
    }

    clientEffectTemplate->fetch();
    return clientEffectTemplate;
}

ClientEffect *ClientEffectTemplateList::createClientEffect(const CrcString &filename, const CellProperty *cell, const Vector &position, const Vector &up)
{
    const ClientEffectTemplate *const clientEffectTemplate = fetch(filename);
    if (!clientEffectTemplate)
        return nullptr;
    ClientEffect *const clientEffect = clientEffectTemplate->createClientEffect(cell, position, up);
    clientEffectTemplate->release();
    return clientEffect;
}

ClientEffect *ClientEffectTemplateList::createClientEffect(const CrcString &filename, Object *object, const CrcLowerString &hardpoint)
{
    const ClientEffectTemplate *const clientEffectTemplate = fetch(filename);
    if (!clientEffectTemplate)
        return nullptr;
    ClientEffect *const clientEffect = clientEffectTemplate->createClientEffect(object, hardpoint);
    clientEffectTemplate->release();
    return clientEffect;
}

ClientEffect *ClientEffectTemplateList::createClientEffect(const CrcString &filename, Object *object, const Transform &transform)
{
    const ClientEffectTemplate *const clientEffectTemplate = fetch(filename);
    if (!clientEffectTemplate)
        return nullptr;
    ClientEffect *const clientEffect = clientEffectTemplate->createClientEffect(object, transform);
    clientEffectTemplate->release();
    return clientEffect;
}

// erase the entry whose key compares equal to the template's name
void ClientEffectTemplateList::stopTracking(const ClientEffectTemplate *clientEffectTemplate)
{
    if (!clientEffectTemplate || !s_templates)
        return;
    const CrcString *const key = &clientEffectTemplate->getCrcName();
    TemplateMap::iterator found = s_templates->find(key);
    if (found != s_templates->end())
        s_templates->erase(found);
}
