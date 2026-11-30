// SoundTemplateList.h -- the reference counted registry of loaded SoundTemplates.
#ifndef SWG_CLIENT_AUDIO_SOUNDTEMPLATELIST_H
#define SWG_CLIENT_AUDIO_SOUNDTEMPLATELIST_H

#include "Tag.h"

class Iff;
class Sound2;
class SoundTemplate;

class SoundTemplateList
{
public:
    typedef SoundTemplate *(*CreateFunction)(const char *name, Iff &iff);
    typedef SoundTemplate *(*CreateFromFileFunction)(const char *fileName, void *context);

    static void install();                                       // also installs the SD2D / SD3D bindings
    static void remove();
    static bool isInstalled();

    static void assignBinding(Tag tag, CreateFunction createFunction);
    static void removeBinding(Tag tag);

    static void preload(const char *fileName);
    static void releasePreloadedAssets();

    static const SoundTemplate *fetch(const char *fileName, CreateFromFileFunction createFromFile = nullptr, void *context = nullptr);
    static const SoundTemplate *fetch(Iff &iff);
    static const SoundTemplate *fetch(const SoundTemplate *soundTemplate);
    static const SoundTemplate *fetchNew(SoundTemplate *soundTemplate);
    static void release(const SoundTemplate *soundTemplate);

    static Sound2 *createSound(const char *fileName);

    // diagnostics for tests
    static int getNamedCount();
    static int getAnonymousCount();
    static int getBindingCount();

private:
    static void addAnonymousSoundTemplate(SoundTemplate *soundTemplate);
    static void addNamedSoundTemplate(SoundTemplate *soundTemplate);
    static void removeSoundTemplate(SoundTemplate *soundTemplate);
};

#endif
