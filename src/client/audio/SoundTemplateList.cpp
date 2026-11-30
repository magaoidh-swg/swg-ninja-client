// SoundTemplateList.cpp -- see SoundTemplateList.h.
#include "SoundTemplateList.h"

#include "Audio.h"
#include "AudioServices.h"
#include "CrcStrings.h"
#include "FrameStutter.h"
#include "Iff.h"
#include "Sound2dTemplate.h"
#include "Sound3dTemplate.h"
#include "SoundTemplate.h"

#include <map>
#include <set>
#include <vector>

namespace
{
    struct CrcLess
    {
        bool operator()(const CrcString *a, const CrcString *b) const { return *a < *b; }
    };

    typedef std::map<const CrcString *, SoundTemplate *, CrcLess> NamedMap;
    typedef std::map<Tag, SoundTemplateList::CreateFunction> BindingMap;
    typedef std::set<SoundTemplate *> AnonymousSet;

    bool          s_installed = false;
    NamedMap     *s_named = nullptr;
    BindingMap   *s_bindings = nullptr;
    AnonymousSet *s_anonymous = nullptr;
    std::vector<const SoundTemplate *> s_preloaded;

    void referenceTemplate(const SoundTemplate *t)
    {
        if (t)
            t->addReference();
    }
}

// the maps are created, then the two loader bindings are registered
void SoundTemplateList::install()
{
    s_installed = true;
    s_anonymous = new AnonymousSet;
    s_named = new NamedMap;
    s_bindings = new BindingMap;
    Sound2dTemplate::install();
    Sound3dTemplate::install();
}

bool SoundTemplateList::isInstalled() { return s_installed; }

void SoundTemplateList::remove()
{
    Sound2dTemplate::remove();
    Sound3dTemplate::remove();
    releasePreloadedAssets();
    delete s_anonymous;
    s_anonymous = nullptr;
    delete s_named;
    s_named = nullptr;
    delete s_bindings;
    s_bindings = nullptr;
    s_installed = false;
}

// insert-or-assign
void SoundTemplateList::assignBinding(Tag tag, CreateFunction createFunction)
{
    (*s_bindings)[tag] = createFunction;
}

// erase the key's range (and the whole map if that empties it)
void SoundTemplateList::removeBinding(Tag tag)
{
    s_bindings->erase(tag);
}

// only existing files are preloaded
void SoundTemplateList::preload(const char *fileName)
{
    AudioFileSystem *fs = AudioServices::getFileSystem();
    if (!fs)
        return;
    if (!fs->exists(fileName))                                 // TreeFile::exists(fileName)
        return;
    const SoundTemplate *t = fetch(fileName);
    if (t)
        s_preloaded.push_back(t);
}

// release in reverse order
void SoundTemplateList::releasePreloadedAssets()
{
    while (!s_preloaded.empty())
    {
        const SoundTemplate *t = s_preloaded.back();
        s_preloaded.pop_back();
        release(t);
    }
}

const SoundTemplate *SoundTemplateList::fetch(const char *fileName, CreateFromFileFunction createFromFile, void *context)
{
    if (!Audio::isEnabled())
        return nullptr;

    TemporaryCrcString name(fileName, true);
    NamedMap::iterator it = s_named->find(&name);
    if (it != s_named->end())
    {
        SoundTemplate *t = it->second;
        referenceTemplate(t);
        return t;
    }

    FrameStutter::Scope stutterScope("soundTemplate");          // diagnostics (no counterpart in the original): a sound template loaded in a long frame
    SoundTemplate *created = nullptr;
    if (createFromFile == nullptr)
    {
        AudioFileSystem *fs = AudioServices::getFileSystem();
        if (!fs)
            return nullptr;
        std::unique_ptr<AudioFile> file = fs->open(fileName);
        if (!file)
            return nullptr;
        Iff iff(file->readEntireFile());          // Iff::open -> AbstractFile::readEntireFileAndClose
        if (!iff.isIff())
            return nullptr;
        const Tag tag = iff.getCurrentName();      // the FORM type of the file
        BindingMap::iterator binding = s_bindings->find(tag);
        if (binding == s_bindings->end())
            return nullptr;
        created = binding->second(fileName, iff);
    }
    else
    {
        created = createFromFile(fileName, context);
    }
    addNamedSoundTemplate(created);
    referenceTemplate(created);
    return created;
}

const SoundTemplate *SoundTemplateList::fetch(Iff &iff)
{
    const Tag tag = iff.getCurrentName();
    BindingMap::iterator binding = s_bindings->find(tag);
    if (binding == s_bindings->end())
        return nullptr;
    SoundTemplate *t = binding->second(nullptr, iff);
    addAnonymousSoundTemplate(t);
    referenceTemplate(t);
    return t;
}

const SoundTemplate *SoundTemplateList::fetch(const SoundTemplate *soundTemplate)
{
    referenceTemplate(soundTemplate);
    return soundTemplate;
}

const SoundTemplate *SoundTemplateList::fetchNew(SoundTemplate *soundTemplate)
{
    referenceTemplate(soundTemplate);
    const char *name = soundTemplate->getCrcName().getString();
    if (name != nullptr && *name != '\0')
        addNamedSoundTemplate(soundTemplate);
    else
        addAnonymousSoundTemplate(soundTemplate);
    return soundTemplate;
}

void SoundTemplateList::release(const SoundTemplate *soundTemplate)
{
    if (soundTemplate == nullptr)
        return;
    if (soundTemplate->dropReference() < 1)
    {
        SoundTemplate *t = const_cast<SoundTemplate *>(soundTemplate);
        removeSoundTemplate(t);
        delete t;
    }
}

void SoundTemplateList::addAnonymousSoundTemplate(SoundTemplate *soundTemplate)
{
    s_anonymous->insert(soundTemplate);
}

void SoundTemplateList::addNamedSoundTemplate(SoundTemplate *soundTemplate)
{
    s_named->insert(NamedMap::value_type(&soundTemplate->getCrcName(), soundTemplate));
}

void SoundTemplateList::removeSoundTemplate(SoundTemplate *soundTemplate)
{
    const char *name = soundTemplate->getCrcName().getString();
    if (name != nullptr)
    {
        const CrcString *key = &soundTemplate->getCrcName();
        const size_t erased = s_named->erase(key);
        if (erased == 1)
            return;
    }
    s_anonymous->erase(soundTemplate);
}

Sound2 *SoundTemplateList::createSound(const char *fileName)
{
    const SoundTemplate *t = fetch(fileName);
    Sound2 *sound = nullptr;
    if (t)
    {
        sound = t->createSound();
        release(t);
    }
    return sound;
}

int SoundTemplateList::getNamedCount() { return s_named ? static_cast<int>(s_named->size()) : 0; }
int SoundTemplateList::getAnonymousCount() { return s_anonymous ? static_cast<int>(s_anonymous->size()) : 0; }
int SoundTemplateList::getBindingCount() { return s_bindings ? static_cast<int>(s_bindings->size()) : 0; }
