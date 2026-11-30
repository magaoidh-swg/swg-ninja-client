// ShaderEffectList.cpp -- see ShaderEffectList.h.
#include "ShaderEffectList.h"
#include "LessPointerComparator.h"

#include "CrcStrings.h"
#include "Fatal.h"
#include "Iff.h"
#include "ShaderEffect.h"
#include "ShaderHost.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <string>

namespace
{
    const Tag TAG_EFCT = TAG_STR("EFCT");
    const Tag TAG_NAME = TAG_STR("NAME");

    typedef LessPointerComparator CrcPtrLess;   // CrcString::operator< on the pointees (src/shared/foundation/LessPointerComparator.h)
    typedef std::map<const CrcString *, ShaderEffect *, CrcPtrLess> ShaderEffectMap;
    ShaderEffectMap *s_map = nullptr;
    std::recursive_mutex &mutexRef() { static std::recursive_mutex m; return m; }

    // the file part of a path (after the last '\\' or '/')
    const char *stripPath(const char *filename)
    {
        const char *current = filename + std::strlen(filename);
        while (current != filename && !(*current == '\\' || *current == '/'))
            --current;
        if (*current == '\\' || *current == '/')
            ++current;
        return current;
    }
}

void ShaderEffectList::install()
{
    if (!s_map)
        s_map = new ShaderEffectMap;
}

void ShaderEffectList::remove()
{
    delete s_map;
    s_map = nullptr;
}

void ShaderEffectList::enterCriticalSection() { mutexRef().lock(); }
void ShaderEffectList::leaveCriticalSection() { mutexRef().unlock(); }
int ShaderEffectList::size() { return s_map ? static_cast<int>(s_map->size()) : 0; }

const ShaderEffect *ShaderEffectList::fetch(const CrcString &name) { return fetch(name, true); }

const ShaderEffect *ShaderEffectList::fetch(const char *name)
{
    TemporaryCrcString crc(name, true);
    return fetch(crc);
}

const ShaderEffect *ShaderEffectList::fetchNoCreate(const char *name)
{
    TemporaryCrcString crc(name, true);
    return fetch(crc, false);
}

const ShaderEffect *ShaderEffectList::fetch(const CrcString &name, bool create)
{
    std::lock_guard<std::recursive_mutex> lock(mutexRef());
    if (!s_map)
        Fatal("ShaderEffectList::fetch: not installed");
    ShaderEffectMap::iterator i = s_map->find(&name);
    if (i != s_map->end())
    {
        i->second->fetch();
        return i->second;
    }
    if (!create)
        return nullptr;

    std::vector<uint8_t> bytes;
    if (!ShaderHost::services().loadFile(name.getString(), bytes))
    {
        Warning("could not open effect %s", name.getString());
        if (!ShaderHost::services().loadFile("effect/defaulteffect.eft", bytes))
            Fatal("could not open effect/defaulteffect.eft");
    }
    Iff iff(bytes);
    return fetch(name, iff);
}

const ShaderEffect *ShaderEffectList::fetch(Iff &iff)
{
    PersistentCrcString crc;
    std::lock_guard<std::recursive_mutex> lock(mutexRef());
    return fetch(crc, iff);
}

const ShaderEffect *ShaderEffectList::fetch(const CrcString &name, Iff &iff)
{
    if (iff.atEndOfForm())
        return nullptr;
    const Tag tag = iff.getCurrentName();
    if (tag == TAG_NAME && !iff.isCurrentForm())
    {
        iff.enterChunk(TAG_NAME);
        std::string buffer = iff.read_string();
        iff.exitChunk();
        // bad assets: the effect path is not a real file -> strip the path and look in effect\.
        if (!ShaderHost::services().fileExists(buffer.c_str()))
        {
            Warning("full path effect name (%s) detected", buffer.c_str());
            buffer = std::string("effect\\") + stripPath(buffer.c_str());
        }
        return fetch(buffer.c_str());
    }
    if (tag == TAG_EFCT)
    {
        ShaderEffect *shaderEffect = new ShaderEffect(name, iff);
        if (!name.isEmpty())
            s_map->insert(std::make_pair(static_cast<const CrcString *>(&shaderEffect->m_name), shaderEffect));
        shaderEffect->fetch();
        return shaderEffect;
    }
    return nullptr;
}

void ShaderEffectList::remove(const ShaderEffect *shaderEffect)
{
    if (!shaderEffect->getCrcString().isEmpty() && s_map)
        s_map->erase(&shaderEffect->getCrcString());
}
