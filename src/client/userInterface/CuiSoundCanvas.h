// CuiSoundCanvas.h -- the UI library's sound sink (UISoundCanvas) and the client's implementation CuiLayer::SoundCanvas.
#ifndef SWG_CLIENT_USERINTERFACE_CUISOUNDCANVAS_H
#define SWG_CLIENT_USERINTERFACE_CUISOUNDCANVAS_H

#include "UISoundCanvas.h"

#include <map>
#include <string>

class SoundTemplate;


namespace CuiLayer
{
    class SoundCanvas : public UISoundCanvas
    {
    public:
        SoundCanvas();
        virtual ~SoundCanvas();                   // releases every cached template (SoundTemplateList::release)
        // "sound\x" prefixes are stripped, "sound/" is put in front and ".snd" behind when missing; a path seen for the first time is cached with the
        // template SoundTemplateList::fetch returns for it (a reference that keeps the template loaded), then it is played through Audio::playSound
        virtual void Play(const char *name);
        virtual void PlaySoundGenericNegative() const;   // CuiSoundManager::play("negative") (the std::string global)

        // the path builds for `name` (no side effects), exposed for tests
        static std::string buildPath(const char *name);
        size_t getCacheSize() const { return m_cache->size(); }

    private:
        SoundCanvas(const SoundCanvas &);
        SoundCanvas &operator=(const SoundCanvas &);
        typedef std::map<std::string, const SoundTemplate *> TemplateCache;
        TemplateCache *m_cache;                   // +4
    };
}

#endif
