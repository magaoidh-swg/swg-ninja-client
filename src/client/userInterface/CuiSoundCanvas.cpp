// CuiSoundCanvas.cpp -- see CuiSoundCanvas.h.
#include "CuiSoundCanvas.h"

#include "Audio.h"
#include "CuiSoundManager.h"
#include "SoundTemplateList.h"

#include <cstring>

namespace
{
    const std::string s_negative("negative");       // the std::string global
}

CuiLayer::SoundCanvas::SoundCanvas()
    : m_cache(new TemplateCache)
{
}

CuiLayer::SoundCanvas::~SoundCanvas()
{
    // every cached template reference is given back (SoundTemplateList::release on the non-null values), then the map is freed
    for (TemplateCache::const_iterator it = m_cache->begin(); it != m_cache->end(); ++it)
        if (it->second)
            SoundTemplateList::release(it->second);
    delete m_cache;
    m_cache = nullptr;
}

std::string CuiLayer::SoundCanvas::buildPath(const char *name)
{
    std::string path;
    // skips strlen("sound\\") characters from the START of `name` whenever "sound\\" occurs anywhere in it
    if (std::strstr(name, "sound\\"))
        name += std::strlen("sound\\");
    if (!std::strstr(name, "sound/"))
        path.assign("sound/");
    path.append(name);
    if (!std::strstr(name, ".snd"))
        path.append(".snd");
    return path;
}

void CuiLayer::SoundCanvas::Play(const char *name)
{
    const std::string path = buildPath(name);
    // a path seen for the first time keeps a reference to its template: SoundTemplateList::fetch(path, 0, 0) (null while audio is disabled or
    // when the file cannot be loaded -- the null entry is cached all the same, so the fetch is not retried)
    if (m_cache->find(path) == m_cache->end())
        m_cache->insert(std::make_pair(path, SoundTemplateList::fetch(path.c_str())));
    Audio::playSound(path.c_str(), static_cast<const AudioCell *>(nullptr));
}

void CuiLayer::SoundCanvas::PlaySoundGenericNegative() const
{
    CuiSoundManager::play(s_negative);
}
