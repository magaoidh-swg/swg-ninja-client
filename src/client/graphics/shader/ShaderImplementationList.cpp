// ShaderImplementationList.cpp -- see ShaderImplementationList.h.
#include "ShaderImplementationList.h"

#include "Fatal.h"
#include "Iff.h"
#include "ShaderHost.h"
#include "ShaderImplementation.h"

#include <map>
#include <mutex>
#include <string>

namespace
{
    const Tag TAG_IMPL = TAG_STR("IMPL");
    const Tag TAG_NAME = TAG_STR("NAME");

    typedef std::map<std::string, ShaderImplementation *> ShaderImplementationMap;   // key compare: byte-wise strcmp
    ShaderImplementationMap *s_map = nullptr;
    std::recursive_mutex &mutexRef() { static std::recursive_mutex m; return m; }
}

void ShaderImplementationList::install()
{
    // ExitChain::add(remove, "ShaderImplementationList")  -- the host application owns the exit chain; remove() is public.
    if (!s_map)
        s_map = new ShaderImplementationMap;
}

void ShaderImplementationList::remove()
{
    delete s_map;
    s_map = nullptr;
}

void ShaderImplementationList::enterCriticalSection() { mutexRef().lock(); }
void ShaderImplementationList::leaveCriticalSection() { mutexRef().unlock(); }
int ShaderImplementationList::size() { return s_map ? static_cast<int>(s_map->size()) : 0; }

const ShaderImplementation *ShaderImplementationList::fetch(const char *name)
{
    std::lock_guard<std::recursive_mutex> lock(mutexRef());
    if (!s_map)
        Fatal("ShaderImplementationList::fetch: not installed");
    ShaderImplementationMap::iterator i = s_map->find(name);
    if (i != s_map->end())
    {
        i->second->fetch();            // takes the same recursive lock
        return i->second;
    }
    std::vector<uint8_t> bytes;
    if (!ShaderHost::services().loadFile(name, bytes))
        Fatal("ShaderImplementationList: could not open %s", name);
    Iff iff(bytes);
    return fetch(name, iff);
}

const ShaderImplementation *ShaderImplementationList::fetch(Iff &iff)
{
    std::lock_guard<std::recursive_mutex> lock(mutexRef());
    return fetch(static_cast<const char *>(nullptr), iff);
}

const ShaderImplementation *ShaderImplementationList::fetch(const char *name, Iff &iff)
{
    if (iff.atEndOfForm())
        return nullptr;
    const Tag tag = iff.getCurrentName();
    if (tag == TAG_NAME && !iff.isCurrentForm())
    {
        iff.enterChunk(TAG_NAME);
        const std::string path = iff.read_string();
        iff.exitChunk();
        return fetch(path.c_str());
    }
    if (tag == TAG_IMPL)
    {
        ShaderImplementation *impl = new ShaderImplementation(name, iff);
        if (!impl->isSupported())
        {
            delete impl;
            return nullptr;
        }
        if (name)
            s_map->insert(std::make_pair(std::string(impl->getName()), impl));
        impl->fetch();
        return impl;
    }
    return nullptr;
}

void ShaderImplementationList::remove(const ShaderImplementation *shaderImplementation)
{
    const char *name = shaderImplementation->getName();
    if (name && s_map)
        s_map->erase(name);
}
