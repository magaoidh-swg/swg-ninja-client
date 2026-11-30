// PaletteArgbList.cpp -- see PaletteArgbList.h.
#include "PaletteArgbList.h"
#include "ExitChain.h"

PaletteArgbList::Map *PaletteArgbList::ms_map = nullptr;
bool PaletteArgbList::ms_installed = false;

std::recursive_mutex &PaletteArgbList::lock()
{
    static std::recursive_mutex s_lock;   // InitializeCriticalSection by stub, destroyed
    return s_lock;
}

void PaletteArgbList::install()
{
    ms_map = new Map();
    ms_installed = true;
    ExitChain::add(&PaletteArgbList::remove, "PaletteArgbList", 0, false);
}

// every tracked palette is destroyed (dtor + block free), then the map itself.
void PaletteArgbList::remove()
{
    if (ms_map)
    {
        for (Map::iterator it = ms_map->begin(); it != ms_map->end(); ++it)
            delete it->second;
        delete ms_map;
    }
    ms_map = nullptr;
    ms_installed = false;
}

bool PaletteArgbList::isInstalled() { return ms_installed; }

size_t PaletteArgbList::trackedCount()
{
    std::lock_guard<std::recursive_mutex> guard(lock());
    return ms_map ? ms_map->size() : 0;
}

PaletteArgb *PaletteArgbList::fetch(const CrcString &name, bool create)
{
    std::lock_guard<std::recursive_mutex> guard(lock());

    // lower_bound then "!(name < key)" => found
    Map::iterator it = ms_map->lower_bound(&name);
    if (it != ms_map->end() && !(name < *it->first))
    {
        PaletteArgb *palette = it->second;
        ++palette->m_referenceCount;
        return palette;
    }

    if (!create)
        return nullptr;

    PaletteArgb *palette;
    const char *path = name.getString();
    if (PaletteArgb::fileExists(path))
    {
        palette = new PaletteArgb(name);                       // loads the file
        ms_map->insert(std::make_pair(static_cast<const CrcString *>(&palette->m_name), palette));
    }
    else
    {
        Warning("palette [%s] not found, using default palette.", path);
        palette = new PaletteArgb(1);
        palette->getEntry(0) = PackedArgb(0xff00ffffu);        // the checked accessor then store
    }
    ++palette->m_referenceCount;
    return palette;
}

// cdecl: erase the map node whose key matches the palette's name
void PaletteArgbList::stopTracking(const PaletteArgb &palette)
{
    std::lock_guard<std::recursive_mutex> guard(lock());
    const char *s = palette.getName().getString();
    if (s == nullptr || *s == '\0')
        return;
    Map::iterator it = ms_map->find(&palette.getName());
    if (it != ms_map->end())
        ms_map->erase(it);
}

// TemporaryCrcString(name, normalise=true) then fetch(name, false)
PaletteArgb *PaletteArgbList::fetchExisting(const char *name)
{
    TemporaryCrcString key(name, true);
    return fetch(key, false);
}

void PaletteArgbList::releasePalette(PaletteArgb *palette) { palette->release(); }

void PaletteArgbList::registerAssetHandlers(bool registryEnabled, RegisterFunction registerFunction)
{
    if (registryEnabled && registerFunction)
        registerFunction("pal", &PaletteArgbList::fetchExisting, &PaletteArgbList::releasePalette);
}
